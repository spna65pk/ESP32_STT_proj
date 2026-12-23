import argparse
import csv
from datetime import datetime
from pathlib import Path
import struct
import time
import wave

import numpy as np
import serial


MAGIC = b"ACAP"
HEADER = struct.Struct("<4sBHQ")
MAX_PAYLOAD = 8192
READ_CHUNK = 1 << 20  # do 1 MB na jedno wywołanie read

FRAME_READY = 0
FRAME_METADATA = 1
FRAME_RAW = 2
FRAME_S24 = 3
FRAME_ZERO_STUFFED = 4
FRAME_DONE = 5
FRAME_ERROR = 6
FRAME_HPF = 7
FRAME_STATS = 8
FRAME_TIMING = 9

# Ile dłużej niż teoretyczny czas nagrania tolerujemy, zanim ostrzeżemy.
TIME_TOLERANCE_S = 0.5


class FrameReader:
    def __init__(self, port):
        self.port = port
        self.buffer = bytearray()
        self.strict = False  # w trybie strict śmieci przed ramką = błąd

    def _try_parse(self):
        if self.strict:
            # W trakcie nagrania każda ramka musi zaczynać się od ACAP.
            # Bufor może zawierać tylko część magica, więc porównujemy prefiks.
            n = min(len(self.buffer), len(MAGIC))
            if n and self.buffer[:n] != MAGIC[:n]:
                raise RuntimeError(
                    "Utrata synchronizacji: dane bez nagłówka ramki "
                    "(pierwsze bajty: {})".format(bytes(self.buffer[:16]).hex(" "))
                )
        else:
            marker = self.buffer.find(MAGIC)
            if marker < 0:
                keep = len(MAGIC) - 1
                if len(self.buffer) > keep:
                    del self.buffer[:-keep]
                return None
            if marker:
                del self.buffer[:marker]

        if len(self.buffer) < HEADER.size:
            return None

        _, frame_type, payload_size, first_index = HEADER.unpack_from(self.buffer)
        if payload_size > MAX_PAYLOAD:
            if self.strict:
                raise RuntimeError("Nieprawidłowy rozmiar ramki: {}".format(payload_size))
            del self.buffer[:1]  # fałszywy magic, szukaj dalej
            return None

        frame_size = HEADER.size + payload_size
        if len(self.buffer) < frame_size:
            return None

        payload = bytes(self.buffer[HEADER.size:frame_size])
        del self.buffer[:frame_size]
        return frame_type, first_index, payload

            

    def read_frame(self, timeout):
        deadline = time.monotonic() + timeout
        while True:
            frame = self._try_parse()
            if frame is not None:
                return frame

            remaining = deadline - time.monotonic()
            if remaining <= 0:
                raise TimeoutError("Timed out waiting for a capture frame")

            self.port.timeout = min(remaining, 1.0)
            chunk = self.port.read(max(1, min(READ_CHUNK, self.port.in_waiting)))
            if chunk:
                self.buffer.extend(chunk)


def open_port(port_name):
    # DTR/RTS wyłączone przed otwarciem, żeby nie resetować płytki.
    port = serial.Serial()
    port.port = port_name
    port.baudrate = 115200  # bez znaczenia dla USB CDC
    port.timeout = 0.1
    port.dtr = False
    port.rts = False
    port.open()
    port.reset_input_buffer()
    return port


def wait_for_ready(reader, port, timeout):
    deadline = time.monotonic() + timeout
    next_start_request = 0.0

    while time.monotonic() < deadline:
        now = time.monotonic()
        if now >= next_start_request:
            port.write(b"S")
            port.flush()
            next_start_request = now + 0.5

        try:
            frame_type, _, payload = reader.read_frame(0.5)
        except TimeoutError:
            continue

        if frame_type == FRAME_READY and not payload:
            return

    raise TimeoutError("No ESP32 capture-ready response; check the selected COM port")


def raise_if_error(frame_type, payload):
    if frame_type == FRAME_ERROR:
        code = struct.unpack("<I", payload)[0]
        raise RuntimeError("ESP32 capture failed (error code {})".format(code))


def receive(port, timeout):
    """Odbiera całe nagranie do pamięci. Zero operacji na dyskach w pętli."""
    reader = FrameReader(port)
    wait_for_ready(reader, port, timeout)
    print("ESP gotowe, nagrywam (ok. 10 s)...", flush=True)

    frame_type, _, payload = reader.read_frame(timeout)
    raise_if_error(frame_type, payload)
    if frame_type != FRAME_METADATA or len(payload) != 12:
        raise RuntimeError("Expected capture metadata from ESP32")

    sample_rate, decimation, total = struct.unpack("<III", payload)
    if sample_rate == 0 or decimation == 0 or total == 0:
        raise RuntimeError("Invalid capture metadata from ESP32")

    reader.strict = True
    t_start = time.monotonic()

    chunks = {FRAME_RAW: [], FRAME_S24: []}
    next_index = {FRAME_RAW: 0, FRAME_S24: 0}
    dec_chunks = []          # (first_index, float32 array)
    hpf_chunks = []          # float32 array
    last_dec_index = -1
    overflows = None
    timing = None
    
    while True:
        frame_type, first_index, payload = reader.read_frame(timeout)

        if frame_type == FRAME_DONE:
            t_end = time.monotonic()
            if first_index != total or payload:
                raise RuntimeError("ESP32 reported an inconsistent capture length")
            break

        raise_if_error(frame_type, payload)

        if frame_type in (FRAME_RAW, FRAME_S24):
            if len(payload) % 4:
                raise RuntimeError("Invalid sample payload length")
            if first_index != next_index[frame_type]:
                raise RuntimeError(
                    "Missing or out-of-order samples in frame type {} "
                    "(expected {}, got {})".format(
                        frame_type, next_index[frame_type], first_index
                    )
                )
            arr = np.frombuffer(payload, dtype="<i4")
            chunks[frame_type].append(arr)
            next_index[frame_type] += len(arr)

        elif frame_type == FRAME_ZERO_STUFFED:
            if len(payload) % 4:
                raise RuntimeError("Invalid sample payload length")
            if first_index % decimation:
                raise RuntimeError("Invalid decimated sample index")
            arr = np.frombuffer(payload, dtype="<f4")
            if len(arr):
                if first_index <= last_dec_index:
                    raise RuntimeError("Overlapping decimated sample frames")
                last_dec_index = first_index + (len(arr) - 1) * decimation
                dec_chunks.append((first_index, arr))

        elif frame_type == FRAME_HPF:
            if len(payload) % 4:
                raise RuntimeError("Invalid sample payload length")
            hpf_chunks.append(np.frombuffer(payload, dtype="<f4"))
        
        elif frame_type == FRAME_STATS:
            if len(payload) != 4:
                raise RuntimeError("Invalid stats payload")
            overflows = struct.unpack("<I", payload)[0]
            
        elif frame_type == FRAME_TIMING:
                    if len(payload) != 52:
                        raise RuntimeError("Invalid timing payload")
                    (cpu_hz, blocks, call_max, post_max, hpf_max,
                     call_sum, post_sum, hpf_sum, hpf_smp) = struct.unpack("<IIIIIQQQQ", payload)
                    timing = {
                        "cpu_hz": cpu_hz, "blocks": blocks,
                        "call_max": call_max, "post_max": post_max, "hpf_max": hpf_max,
                        "call_sum": call_sum, "post_sum": post_sum,
                        "hpf_sum": hpf_sum, "hpf_samples": hpf_smp,
                    }        
        else:
            raise RuntimeError("Unexpected frame type {}".format(frame_type))

    for ft, n in next_index.items():
        if n != total:
            raise RuntimeError(
                "Incomplete stream for frame type {}: got {}, expected {}".format(
                    ft, n, total
                )
            )

    raw = np.concatenate(chunks[FRAME_RAW])
    s24 = np.concatenate(chunks[FRAME_S24])
    

    expected_dec = (total + decimation - 1) // decimation
    dec_values = np.concatenate([a for _, a in dec_chunks]) if dec_chunks else np.empty(0, "<f4")
    if len(dec_values) != expected_dec:
        raise RuntimeError(
            "Incomplete decimated stream: got {}, expected {}".format(
                len(dec_values), expected_dec
            )
        )
    
    hpf_values = np.concatenate(hpf_chunks) if hpf_chunks else np.empty(0, "<f4")
    if len(hpf_values) != expected_dec:
        raise RuntimeError("Incomplete HPF stream")
    
    # Zero-stuffing: wartości na indeksach będących wielokrotnością decimation.
    zero_stuffed = np.zeros(total, dtype=np.float32)
    for first_index, arr in dec_chunks:
        idx = first_index + np.arange(len(arr)) * decimation
        zero_stuffed[idx] = arr

    return {
        "sample_rate": sample_rate,
        "decimation": decimation,
        "total": total,
        "raw": raw,
        "s24": s24,
        "dec": dec_values,
        "hpf": hpf_values,
        "zero_stuffed": zero_stuffed,
        "elapsed": t_end - t_start,
        "overflows": overflows,
        "timing": timing,
    }


def check_quality(data):
    ok = True

    ovf = data["overflows"]
    if ovf is None:
        print("Brak statystyk przepełnień z ESP.")
    elif ovf > 0:
        ok = False
        print("OSTRZEŻENIE: DMA I2S przepełniło się {} razy, próbki zostały zgubione.".format(ovf))
    else:
        print("Przepełnienia DMA I2S: 0 (brak utraty próbek).")

    expected = data["total"] / data["sample_rate"]
    elapsed = data["elapsed"]
    print("Czas transmisji: {:.2f} s (oczekiwane ~{:.2f} s)".format(elapsed, expected))
    if elapsed > expected + TIME_TOLERANCE_S:
        ok = False
        print(
            "OSTRZEŻENIE: transmisja trwała dłużej niż nagranie. ESP mogło nie nadążać "
            "z wysyłką, więc DMA I2S mogło się przepełnić i próbki mogły zostać "
            "zgubione (nie widać tego w indeksach)."
        )

    mismatch = int(np.count_nonzero(data["s24"] != (data["raw"] >> 8)))
    if mismatch:
        print("UWAGA: s24 != raw >> 8 dla {} próbek (sprawdź ics43434_to_s24)".format(mismatch))

    return ok


def save_csv(path, values, float_format=None):
    with open(path, "w", newline="", encoding="ascii") as f:
        writer = csv.writer(f)
        writer.writerow(("sample_index", "value"))
        if float_format:
            writer.writerows((i, format(v, float_format)) for i, v in enumerate(values.tolist()))
        else:
            writer.writerows(enumerate(values.tolist()))


def save_wav(path, x, fs):
    x16 = np.clip(np.round(x * 32767.0), -32768, 32767).astype("<i2")
    with wave.open(str(path), "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(fs)
        w.writeframes(x16.tobytes())

def report_timing(data, capture_dir=None):
    t = data["timing"]
    if t is None or t["blocks"] == 0:
        print("Brak ramki z pomiarem czasu.")
        return
    us = lambda c: 1e6 * c / t["cpu_hz"]
    b = t["blocks"]
    lines = [
        "CPU {:.0f} MHz, bloków: {}".format(t["cpu_hz"] / 1e6, b),
        "Całe wywołanie (z czekaniem na I2S): śr. {:.1f} us, max {:.1f} us".format(us(t["call_sum"] / b), us(t["call_max"])),
        "Po odczycie (konw.+decym.+HPF):      śr. {:.1f} us, max {:.1f} us".format(us(t["post_sum"] / b), us(t["post_max"])),
        "Tylko HPF:                           śr. {:.1f} us/blok, max {:.1f} us, {:.1f} cykli/próbkę".format(
            us(t["hpf_sum"] / b), us(t["hpf_max"]), t["hpf_sum"] / t["hpf_samples"]),
    ]
    print("\n".join(lines))
    if capture_dir is not None:
        (capture_dir / "timing.txt").write_text("\n".join(lines), encoding="utf-8")


def capture(port_name, output_root, timeout):
    print("Czekam na ESP (zresetuj płytkę, jeśli to trwa)...", flush=True)
    port = open_port(port_name)
    try:
        data = receive(port, timeout)
    finally:
        port.close()

    ok = check_quality(data)

    capture_dir = output_root / datetime.now().strftime("capture_%Y%m%d_%H%M%S_%f")
    capture_dir.mkdir(parents=True, exist_ok=False)

    report_timing(data, capture_dir)
    
    print("Odebrano, zapisuję pliki...", flush=True)
    fs_dec = data["sample_rate"] // data["decimation"]

    save_csv(capture_dir / "raw.csv", data["raw"])
    save_csv(capture_dir / "converted_s24.csv", data["s24"])
    save_csv(capture_dir / "decimated_zero_stuffed_48k.csv", data["zero_stuffed"], ".9g")
    save_csv(capture_dir / "hpf_16k.csv", data["hpf"], ".9g")

    save_wav(capture_dir / "decimated_16k.wav", data["dec"], fs_dec)
    save_wav(capture_dir / "hpf_16k.wav", data["hpf"], fs_dec)

    print(
        "Saved {} samples at {} Hz (decimation factor {}) to {}{}".format(
            data["total"], data["sample_rate"], data["decimation"], capture_dir,
            "" if ok else "  [UWAGA: możliwa utrata próbek]",
        )
    )


def main():
    parser = argparse.ArgumentParser(
        description="Capture the ESP32 DSP pipeline and save CSV files (+ WAV)."
    )
    parser.add_argument("port", help="USB Serial/JTAG COM port, for example COM5")
    parser.add_argument(
        "--output-dir",
        type=Path,
        default=Path(__file__).resolve().parents[1] / "captures",
        help="Directory for capture folders (default: repository captures/)",
    )
    parser.add_argument("--timeout", type=float, default=60.0,
                        help="Seconds to wait for each capture response (default: 60)")
    args = parser.parse_args()
    capture(args.port, args.output_dir, args.timeout)


if __name__ == "__main__":
    main()