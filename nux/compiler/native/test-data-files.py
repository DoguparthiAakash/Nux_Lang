"""SDK integration tests. Producer packages are used only to create independent fixtures."""
import csv
import io
import json
from pathlib import Path
import subprocess
import tempfile
import wave
import xml.etree.ElementTree as ET

from docx import Document
from openpyxl import Workbook
from PIL import Image
import numpy as np
from safetensors.numpy import save_file
import torch

sdk = Path("out/preview-26").resolve()
def run(*args, ok=True):
    p = subprocess.run([sdk / "nux.exe", *args], capture_output=True, encoding="utf-8", timeout=60)
    assert (p.returncode == 0) == ok, (args,p.stdout,p.stderr)
    return p.stdout
def rows(text):
    return list(csv.reader(io.StringIO(text)))

with tempfile.TemporaryDirectory() as d:
    root = Path(d)
    src = root/"scores.csv"
    src.write_text('id,score\n"one, two",3\nsecond,-2\nthird,3\n')
    assert rows(run("data","sort",src,"score"))[1:]==[["second","-2"],["one, two","3"],["third","3"]]
    assert run("data","apply",src,"score",sdk/"native/data_column.nux").strip()=="4"
    src.write_text("score\n1\nbad\n")
    run("data","apply",src,"score",sdk/"native/data_column.nux",ok=False)
    chart=ET.fromstring(run("run",sdk/"native/table_chart.nux"))
    assert [n.text for n in chart if n.tag.endswith("}text")]==["40","12","12","7"]
    doc=Document();doc.add_paragraph("Sensor A");doc.add_paragraph("Ready");doc.save(root/"log.docx")
    assert run("data","read",root/"log.docx").splitlines()==["Sensor A","Ready"]
    wb=Workbook();ws=wb.create_sheet("Readings");ws["A1"]="label";ws["C1"]="value";ws["C2"]=12;wb.save(root/"book.xlsx")
    assert rows(run("data","read",root/"book.xlsx","Readings"))==[["label","","value"],["","","12"]]
    run("data","read",root/"book.xlsx","missing",ok=False)
    save_file({"weights":np.array([[1,2,3]],dtype=np.float32)},root/"w.safetensors")
    assert rows(run("data","read",root/"w.safetensors"))[1]==["weights","F32","1x3","0","12"]
    assert rows(run("data","tensor",root/"w.safetensors","weights"))[1:]==[["0","1"],["1","2"],["2","3"]]
    run("data","tensor",root/"w.safetensors","unknown",ok=False)
    torch.save({"weights":torch.tensor([1,2,3])},root/"w.pt")
    assert any(r[0].endswith("/data.pkl") for r in rows(run("data","read",root/"w.pt")))
    Image.new("RGB",(4,3)).save(root/"img.png")
    assert "width=4\nheight=3" in run("data","read",root/"img.png")
    with wave.open(str(root/"a.wav"),"wb") as w:
        w.setparams((1,2,8000,0,"NONE",""));w.writeframes(b"\0"*160)
    assert "sample_rate=8000" in run("data","read",root/"a.wav")
    with (root/"box.mp4").open("wb") as f:
        f.write(bytes.fromhex("000000186674797069736f6d0000020069736f6d69736f32"))
    assert run("data","read",root/"box.mp4").strip()=="major_brand=isom"
    run("data","fetch","file:///sample",root/"output",ok=False)
    program=root/"program.nux"
    program.write_text("""use datafiles;
func main(){
    let word=read_data("log.docx"); assert(data_ok()); print(word);
    let sheet=read_sheet("book.xlsx","Readings"); assert(data_ok()); print(sheet);
    let meta=read_data("w.safetensors"); assert(data_ok()); print(meta);
    let tensor=read_tensor("w.safetensors","weights"); assert(data_ok()); print(tensor);
    let archive=read_data("w.pt"); assert(data_ok()); print(archive);
    let photo=read_data("img.png"); assert(data_ok()); print(photo);
    let audio=read_data("a.wav"); assert(data_ok()); print(audio);
    let movie=read_data("box.mp4"); assert(data_ok()); print(movie);
    let missing=read_text("missing.txt"); assert(!data_ok());
    let saved=write_new_text("result.txt","copy"); assert(data_ok());
    let duplicate=write_new_text("result.txt","wrong"); assert(!data_ok());
    let result=read_text("result.txt"); assert(data_ok()); print(result);
}
""",encoding="ascii")
    exe=root/"analysis.exe"
    run("build",program,exe)
    p=subprocess.run([exe],cwd=root,capture_output=True,text=True,timeout=60)
    assert p.returncode==0,(p.stdout,p.stderr)
    for part in ["Sensor A","label","F32","data.pkl","width=4","sample_rate=8000","major_brand=isom","copy"]:
        assert part in p.stdout,(part,p.stdout)
    p=subprocess.run([sdk/"nux.exe","run",sdk/"native/data_program.nux"],cwd=root,capture_output=True,text=True,timeout=60)
    assert p.returncode==0,(p.stdout,p.stderr)
    assert rows((root/"ranked.csv").read_text())==[["sensor","score"],["beta","12"],["alpha","40"]]
    assert [n.text for n in ET.parse(root/"scores.svg").getroot() if n.tag.endswith("}text")]==["12","40"]
print("Nux tables, charts, CSV, Word, Excel, tensor/checkpoint and media fixtures passed.")

