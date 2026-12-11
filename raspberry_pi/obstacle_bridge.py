"""
Raspberry Pi <-> Arduino Mega bridge.

Modes
  Data logging:  python obstacle_bridge.py --log data.csv --label S
  Live mode:     python obstacle_bridge.py --model obstacle_model.joblib
  Dispatch:      python obstacle_bridge.py --model obstacle_model.joblib --go 2

In live mode the latest second of distance readings is classified whenever
the Mega sends "REQ:CLASSIFY", and the answer "C:S" or "C:D" is sent back.
"""
import argparse
import csv
import os
import time
from collections import deque

import joblib
import serial

from features import WINDOW, extract_features

LABEL_NAMES = {"S": "static", "D": "dynamic"}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--port", default="/dev/ttyACM0")
    ap.add_argument("--baud", type=int, default=115200)
    ap.add_argument("--model")
    ap.add_argument("--log", help="CSV file to append readings to")
    ap.add_argument("--label", choices=["S", "D"], help="label for logged data")
    ap.add_argument("--go", type=int, help="dispatch robot to this room number")
    args = ap.parse_args()

    if args.log and not args.label:
        ap.error("--log needs --label S or D")
    model = joblib.load(args.model) if args.model else None

    mega = serial.Serial(args.port, args.baud, timeout=0.1)
    time.sleep(2)
    if args.go:
        mega.write(f"GO:{args.go}\n".encode())

    window = deque(maxlen=WINDOW)
    session = int(time.time())
    writer, fh = None, None
    if args.log:
        new = not os.path.exists(args.log)
        fh = open(args.log, "a", newline="")
        writer = csv.writer(fh)
        if new:
            writer.writerow(["distance", "label", "session"])
        print(f"Logging '{LABEL_NAMES[args.label]}' data, Ctrl+C to stop")

    try:
        while True:
            line = mega.readline().decode(errors="ignore").strip()
            if not line:
                continue

            if line.startswith("D:"):
                # "D:<front>,<left>,<right>" - the SVM uses the front sensor
                d = float(line[2:].split(",")[0])
                window.append(d)
                if writer:
                    writer.writerow([d, args.label, session])

            elif line == "REQ:CLASSIFY" and model is not None:
                if len(window) < WINDOW:
                    cls = "S"  # not enough data yet: be safe
                else:
                    cls = model.predict([extract_features(list(window))])[0]
                mega.write(f"C:{cls}\n".encode())
                print(f"Obstacle classified as {LABEL_NAMES[cls]}")

            else:
                print(f"[mega] {line}")
    except KeyboardInterrupt:
        pass
    finally:
        if fh:
            fh.close()
        mega.close()


if __name__ == "__main__":
    main()
