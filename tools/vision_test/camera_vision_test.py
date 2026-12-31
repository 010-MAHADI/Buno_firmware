"""Laptop-only local face detection and on-demand Gemini vision test."""

from __future__ import annotations

import argparse
import base64
import json
import re
import sys
import time
import urllib.error
import urllib.request
from datetime import datetime

VISION_URL = "http://127.0.0.1:8765/vision"
DEFAULT_PROMPT = "এই ছবিতে কী দেখা যাচ্ছে? ছবির সংক্ষিপ্ত বর্ণনা বাংলায় দাও।"
SENSITIVE_TEXT = re.compile(
    r"(?:AIza"
    r"[0-9A-Za-z_-]{20,}|"
    "sk-"
    r"[A-Za-z0-9]{20,}|gh[pousr]_[A-Za-z0-9]{20,})"
)


def build_vision_request(image_bytes: bytes, prompt: str) -> bytes:
    if not image_bytes:
        raise ValueError("JPEG image is empty")
    if not image_bytes.startswith(b"\xff\xd8\xff"):
        raise ValueError("Image must be a JPEG")
    if not prompt.strip():
        raise ValueError("Prompt must not be empty")
    return json.dumps(
        {
            "image_base64": base64.b64encode(image_bytes).decode("ascii"),
            "prompt": prompt.strip(),
        },
        ensure_ascii=False,
    ).encode("utf-8")


def extract_answer(response: dict[str, object], prompt: str) -> str:
    answer = response.get("response")
    if not isinstance(answer, str) or not answer.strip():
        raise ValueError("Vision server returned an empty answer")
    answer = answer.strip()
    if answer == prompt.strip():
        raise ValueError("Vision server echoed the prompt instead of answering")
    if SENSITIVE_TEXT.search(answer):
        raise ValueError("Credential-like output was suppressed")
    return answer


def send_frame(image_bytes: bytes, prompt: str, server_url: str = VISION_URL) -> str:
    body = build_vision_request(image_bytes, prompt)
    request = urllib.request.Request(
        server_url,
        data=body,
        headers={"Content-Type": "application/json"},
        method="POST",
    )
    try:
        with urllib.request.urlopen(request, timeout=75) as response:
            result = json.loads(response.read().decode("utf-8"))
    except urllib.error.HTTPError as error:
        raise RuntimeError(f"Vision server returned HTTP {error.code}") from None
    except (urllib.error.URLError, TimeoutError, json.JSONDecodeError):
        raise RuntimeError("Vision server request failed") from None
    if not isinstance(result, dict):
        raise ValueError("Vision server returned an invalid response")
    return extract_answer(result, prompt)


def main() -> int:
    for stream in (sys.stdout, sys.stderr):
        reconfigure = getattr(stream, "reconfigure", None)
        if reconfigure:
            reconfigure(encoding="utf-8", errors="replace")

    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--camera", type=int, default=0, help="Camera device index")
    parser.add_argument("--server-url", default=VISION_URL)
    parser.add_argument("--prompt", default=DEFAULT_PROMPT)
    parser.add_argument("--log-interval", type=float, default=1.0)
    args = parser.parse_args()
    if args.log_interval <= 0:
        parser.error("--log-interval must be positive")

    try:
        import cv2
    except ImportError:
        print(
            "OpenCV is missing. Install opencv-python into the documented F: folder.",
            file=sys.stderr,
        )
        return 2

    camera = cv2.VideoCapture(args.camera, cv2.CAP_DSHOW)
    if not camera.isOpened():
        camera.release()
        camera = cv2.VideoCapture(args.camera)
    if not camera.isOpened():
        camera.release()
        print(f"camera_open_failed: index={args.camera}", file=sys.stderr)
        return 2

    cascade_path = cv2.data.haarcascades + "haarcascade_frontalface_default.xml"
    detector = cv2.CascadeClassifier(cascade_path)
    if detector.empty():
        camera.release()
        print("face_detector_load_failed", file=sys.stderr)
        return 2

    print("Camera active. Press V to send one JPEG to Gemini; Q to quit.")
    last_log = 0.0
    frame = None
    try:
        while True:
            ok, frame = camera.read()
            if not ok or frame is None:
                print("camera_frame_read_failed", file=sys.stderr)
                return 2
            gray = cv2.cvtColor(frame, cv2.COLOR_BGR2GRAY)
            faces = detector.detectMultiScale(
                gray, scaleFactor=1.1, minNeighbors=5, minSize=(30, 30)
            )
            now = time.monotonic()
            if now - last_log >= args.log_interval:
                stamp = datetime.now().strftime("%H:%M:%S")
                if len(faces):
                    details = "; ".join(
                        f"x={x}, y={y}, width={width}, height={height}"
                        for x, y, width, height in faces
                    )
                    print(f"[{stamp}] face detected ({len(faces)}): {details}")
                else:
                    print(f"[{stamp}] no face detected")
                last_log = now

            for x, y, width, height in faces:
                cv2.rectangle(frame, (x, y), (x + width, y + height), (0, 220, 0), 2)
            cv2.imshow("Buno laptop vision test", frame)
            key = cv2.waitKey(1) & 0xFF
            if key == ord("q"):
                break
            if key == ord("v"):
                encoded, jpeg = cv2.imencode(
                    ".jpg", frame, [cv2.IMWRITE_JPEG_QUALITY, 90]
                )
                if not encoded:
                    print("jpeg_encode_failed", file=sys.stderr)
                    continue
                print("Sending one JPEG to the Buno vision server...")
                try:
                    print("Gemini:", send_frame(jpeg.tobytes(), args.prompt, args.server_url))
                except (RuntimeError, ValueError) as error:
                    print(f"vision_request_failed: {error}", file=sys.stderr)
    finally:
        camera.release()
        cv2.destroyAllWindows()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
