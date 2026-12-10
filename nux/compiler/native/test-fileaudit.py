"""Compare Nux against independent CSV readers. Run from the native SDK workspace."""
import csv
import io
import math
import subprocess
import sys
import tempfile
from pathlib import Path

sdk=Path("out/preview-26/nux.exe").resolve()
def parsed(value):
    return list(csv.DictReader(io.StringIO(value)))

with tempfile.TemporaryDirectory() as tmp:
    base=Path(tmp)
    csvfile=base/"sample.csv"
    csvfile.write_bytes(b'\xef\xbb\xbfname,n,flag\r\n"a,\r\nb",1,yes\r\n"quote""d",-1.0,\r\nz,3,no')
    (base/"bad.csv").write_text('a,b\nbroken\n')
    (base/"empty.csv").write_text("x\n")
    (base/"test.nux").write_text('''use fileaudit;
func main(){
    let profile=csv_profile_missing("sample.csv","-1");assert(data_ok(),profile);print(profile);
    let page=csv_rows("sample.csv",0,1);assert(data_ok(),page);
    let saved=write_new_text("page.csv",clone(page));assert(data_ok(),saved);
    let past=csv_rows("sample.csv",4,2);assert(data_ok(),past);
    let eof=write_new_text("past.csv",clone(past));assert(data_ok(),eof);
    let info=file_info("sample.csv");assert(data_ok(),info);
    let meta=write_new_text("info.csv",clone(info));assert(data_ok(),meta);
    let cols=csv_columns("sample.csv");assert(data_ok(),cols);
    let headers=write_new_text("cols.csv",clone(cols));assert(data_ok(),headers);
    let files=list_files(".");assert(data_ok(),files);
    let inventory=write_new_text("files.csv",clone(files));assert(data_ok(),inventory);
    let header=csv_profile("empty.csv");assert(data_ok(),header);
    let empty=write_new_text("empty-profile.csv",clone(header));assert(data_ok(),empty);
    let bad=csv_profile("bad.csv");assert(!data_ok());
    let copy=csv_export_rows("sample.csv","full.csv");assert(data_ok(),copy);
    let dup=csv_export_rows("sample.csv","full.csv");assert(!data_ok());
    let failure=csv_export_rows("bad.csv","partial.csv");assert(!data_ok());
    let missing=file_info("absent.csv");assert(!data_ok());
}''')
    p=subprocess.run([sdk,"run","test.nux"],cwd=base,capture_output=True,text=True,timeout=60)
    assert p.returncode==0,(p.stdout,p.stderr)
    assert not (base/"partial.csv").exists()
    assert parsed((base/"full.csv").read_text())==parsed(csvfile.read_text(encoding="utf-8-sig"))
    name,num,flag=parsed(p.stdout)
    assert [r["rows"] for r in (name,num,flag)]==["3"]*3
    assert (num["numeric"],num["missing"],num["mean"],num["population_sd"])==("2","1","2","1")
    assert flag["missing"]=="1" and flag["text"]=="2" and flag["mean"]==""
    assert parsed((base/"page.csv").read_text())==[{"name":"a,\nb","n":"1","flag":"yes"}]
    assert not parsed((base/"past.csv").read_text())
    assert int(parsed((base/"info.csv").read_text())[0]["bytes"])==csvfile.stat().st_size
    assert [x["name"] for x in parsed((base/"cols.csv").read_text())]==["name","n","flag"]
    assert any(Path(x["path"])==csvfile for x in parsed((base/"files.csv").read_text()))
    assert parsed((base/"empty-profile.csv").read_text())[0]["rows"]=="0"
print("File inventory, CSV schema, paging, statistics and error handling passed.",flush=True)

if len(sys.argv)>1:
    import numpy as np
    import pandas as pd
    source,dest=map(Path,sys.argv[1:])
    for file in sorted(source.glob("*.csv")):
        for suffix,marker in [("profile",None),("minus-one",-1)]:
            stats=None
            for chunk in pd.read_csv(file,chunksize=65536):
                if marker is not None: chunk=chunk.mask(chunk==marker)
                a=chunk.to_numpy(dtype=float)
                counts=np.sum(~np.isnan(a),axis=0)
                m=chunk.mean().fillna(0).to_numpy()
                m2=chunk.var(ddof=0).fillna(0).to_numpy()*counts
                lo=chunk.min().to_numpy();hi=chunk.max().to_numpy()
                if stats is None:
                    stats=(counts,m,m2,lo,hi,len(chunk)); names=list(chunk.columns)
                else:
                    n,mean,ss,low,high,rows=stats
                    total=n+counts;delta=m-mean;den=np.maximum(total,1)
                    stats=(total,mean+delta*counts/den,ss+m2+delta**2*n*counts/den,np.fmin(low,lo),np.fmax(high,hi),rows+len(chunk))
            n,means,ss,lo,hi,rows=stats
            table=parsed((dest/(file.stem+"-"+suffix+".csv")).read_text())
            assert [r["column"] for r in table]==names
            for i,r in enumerate(table):
                assert [int(r[k]) for k in ("index","rows","numeric","missing","text")]==[i,rows,n[i],rows-n[i],0],r
                for k,value in [("min",lo[i]),("max",hi[i]),("mean",means[i]),("population_sd",math.sqrt(ss[i]/n[i]))]:
                    assert math.isclose(float(r[k]),value,rel_tol=2e-9,abs_tol=1e-11),(file,k,r,value)
            print(file.name,suffix,rows,"rows",len(names),"columns",int(rows*len(names)-n.sum()),"missing",flush=True)

