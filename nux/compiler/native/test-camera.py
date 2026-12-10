"""Run with the OpenCV add-on interpreter. Uses a recorded frame only."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import cv2
import numpy as np

sdk = Path("out/preview-26").resolve()
pipeline = sdk / "examples/device_lab/capture.nux"
env = dict(os.environ, NUX_OPENCV_PYTHON=sys.executable)
with tempfile.TemporaryDirectory() as tmp:
    root = Path(tmp)
    video = root / "input.avi"
    writer = cv2.VideoWriter(str(video), cv2.VideoWriter_fourcc(*"MJPG"), 5, (64, 48))
    assert writer.isOpened()
    frame = np.zeros((48,64,3), dtype=np.uint8)
    frame[8:32,12:48] = 255
    writer.write(frame)
    writer.release()
    cap = cv2.VideoCapture(str(video))
    ok, decoded = cap.read()
    cap.release()
    assert ok
    still = root / "frame.png"
    assert cv2.imwrite(str(still), decoded)
    expected = cv2.Canny(cv2.GaussianBlur(cv2.cvtColor(decoded, cv2.COLOR_BGR2GRAY), (3,3),0),40,120)
    assert expected.any()
    for cmd, source in [("camera", ["--video", video]), ("opencv", [still])]:
        dest = root / (cmd + ".png")
        subprocess.run([sdk / "nux.exe", cmd, pipeline, *source, dest], env=env, check=True, timeout=60)
        assert np.array_equal(cv2.imread(str(dest), cv2.IMREAD_GRAYSCALE), expected)
    failed = subprocess.run([sdk / "nux.exe", "camera", pipeline, "32", root/"bad.png"], env=env, timeout=60)
    assert failed.returncode and not (root/"bad.png").exists()
print("Recorded camera and still-image pipelines matched reference pixels")
