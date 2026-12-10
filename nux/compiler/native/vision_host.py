"""Optional OpenCV host for a pipeline emitted by a trusted local Nux program."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile

os.environ["OPENCV_IO_MAX_IMAGE_PIXELS"] = str(4096 * 4096)
os.environ["OPENCV_IO_MAX_IMAGE_WIDTH"] = "4096"
os.environ["OPENCV_IO_MAX_IMAGE_HEIGHT"] = "4096"

def pipeline(sdk, source):
    with tempfile.TemporaryDirectory() as temp:
        exe = Path(temp) / "pipeline.exe"
        subprocess.run([sdk, "build", source, exe], check=True)
        result = subprocess.run([exe], capture_output=True, timeout=10, check=True)
    if len(result.stdout) > 65536:
        raise ValueError("pipeline description exceeds 64 KiB")
    lines = iter(result.stdout.decode("ascii").splitlines())
    stages = []
    for op in lines:
        counts = {"gray": 0, "flip": 0, "blur": 1, "threshold": 1, "canny": 2, "resize": 2}
        if op not in counts or len(stages) >= 64:
            raise ValueError("unknown image operation or too many stages")
        args = []
        for _ in range(counts[op]):
            token = next(lines, "")
            if not token.isascii() or not token.isdigit() or len(token) > 5:
                raise ValueError("expected a nonnegative integer for " + op)
            args.append(int(token))
        if op == "blur" and not (1 <= args[0] <= 31 and args[0] % 2):
            raise ValueError("blur kernel must be odd and between 1 and 31")
        if op == "resize" and not all(1 <= side <= 4096 for side in args):
            raise ValueError("width and height must be between 1 and 4096")
        if op == "threshold" and args[0] > 255 or op == "canny" and not (args[0] < args[1] <= 255):
            raise ValueError("invalid image threshold")
        stages.append((op,args))
    if not stages:
        raise ValueError("empty image pipeline")
    return stages

def main(sdk, script, input_name, output_name, mode="image"):
    import cv2
    import numpy as np
    source, dest = Path(input_name), Path(output_name)
    if dest.exists() or dest.suffix.lower() != ".png":
        raise ValueError("choose a new .png output path")
    stages = pipeline(sdk, script)
    if mode == "image":
        if not source.is_file() or not 0 < source.stat().st_size <= 32*1024*1024:
            raise ValueError("expected an image file of at most 32 MiB")
        image = cv2.imdecode(np.frombuffer(source.read_bytes(), np.uint8), cv2.IMREAD_COLOR)
    else:
        if mode == "camera" and input_name in map(str, range(32)):
            capture = cv2.VideoCapture(int(input_name))
        elif mode == "video" and source.is_file() and 0 < source.stat().st_size <= 128*1024*1024:
            capture = cv2.VideoCapture(str(source.resolve()))
        else:
            raise ValueError("expected camera index 0..31 or a local video of at most 128 MiB")
        try:
            if not capture.isOpened():
                raise ValueError("cannot open capture; check device access or recording")
            ok, image = capture.read()
            if not ok:
                raise ValueError("no frame received")
        finally:
            capture.release()
    if image is None or not all(1 <= side <= 4096 for side in image.shape[:2]):
        raise ValueError("expected a decoded frame up to 4096 x 4096")
    for op, args in stages:
        if op in ("gray", "threshold", "canny") and image.ndim == 3:
            image = cv2.cvtColor(image, cv2.COLOR_BGR2GRAY)
        if op == "blur": image = cv2.GaussianBlur(image, (args[0], args[0]), 0)
        if op == "threshold": image = cv2.threshold(image, args[0], 255, cv2.THRESH_BINARY)[1]
        if op == "canny": image = cv2.Canny(image, *args)
        if op == "resize": image = cv2.resize(image, tuple(args), interpolation=cv2.INTER_LINEAR)
        if op == "flip": image = cv2.flip(image, 1)
    ok, encoded = cv2.imencode(".png", image)
    if not ok:
        raise ValueError("PNG encoding failed")
    # On Windows rename fails if the destination already exists.
    with tempfile.NamedTemporaryFile(dir=dest.parent, delete=False) as f:
        tmp = Path(f.name)
    try:
        tmp.write_bytes(encoded.tobytes())
        tmp.rename(dest)
    finally:
        tmp.unlink(missing_ok=True)
    print(f"OpenCV {cv2.__version__}: {image.shape[1]} x {image.shape[0]}, {len(stages)} stages -> {dest}")

if __name__ == "__main__":
    try:
        main(*sys.argv[1:])
    except Exception as err:
        print("nux opencv:", err, file=sys.stderr)
        sys.exit(1)

