from pathlib import Path
import os,subprocess,tempfile,sys
import cv2,numpy as np
sdk=Path("out/preview-26/nux.exe").resolve()
os.environ["NUX_OPENCV_PYTHON"]=sys.executable
with tempfile.TemporaryDirectory(prefix="nux vision ") as tmp:
    root=Path(tmp)
    def run(src,input,output,ok=True):
        p=subprocess.run([sdk,"opencv",src,input,output],capture_output=True,text=True)
        assert (p.returncode==0)==ok,(p.stdout,p.stderr)
    img=np.zeros((48,64,3),np.uint8)
    img[6:35,5:25]=[20,150,255]
    src=root/"sample image.png";dst=root/"result.png"
    assert cv2.imwrite(str(src),img)
    run("vision_edges.nux",src,dst)
    edges=cv2.Canny(cv2.GaussianBlur(cv2.cvtColor(img,cv2.COLOR_BGR2GRAY),(3,3),0),40,120)
    assert edges.any() and np.array_equal(cv2.imread(str(dst),0),edges)
    keep=dst.read_bytes()
    run("vision_edges.nux",src,dst,False)
    assert dst.read_bytes()==keep
    recipe=root/"other.nux"
    recipe.write_text('use opencv;func main(){cv_resize(32,24);cv_threshold(64);cv_flip_x();}')
    out=root/"other.png"
    run(recipe,src,out)
    expected=cv2.flip(cv2.threshold(cv2.cvtColor(cv2.resize(img,(32,24)),cv2.COLOR_BGR2GRAY),64,255,cv2.THRESH_BINARY)[1],1)
    assert np.array_equal(cv2.imread(str(out),0),expected)
    recipe.write_text('func main(){println("not-a-stage");}')
    fail=root/"fail.png";run(recipe,src,fail,False)
    assert not fail.exists()
print("Real OpenCV pixel comparisons passed",cv2.__version__)

