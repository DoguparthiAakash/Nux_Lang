import csv,subprocess,tempfile
from pathlib import Path
sdk=Path("out/preview-21/nux.exe").resolve()
with tempfile.TemporaryDirectory(prefix="multi test ") as tmp:
    root=Path(tmp)
    def run(*args,ok=True):
        p=subprocess.run([sdk,*args],cwd=root,capture_output=True,text=True,timeout=120)
        assert (p.returncode==0)==ok,(p.stdout,p.stderr)
        return p.stdout
    profiles={line.split()[0] for line in run("targets").splitlines()}
    def results(name):
        dest=root/(name+"_targets")
        rows=list(csv.DictReader((dest/"targets.tsv").read_text().splitlines(),delimiter="\t"))
        assert len(rows)==len(profiles) and {r['profile'] for r in rows}==profiles
        for r in rows:
            folder=dest/r['profile']
            if r["status"]=="ok":
                file=dest/r["file"]
                assert file.parent==folder and file.stem==name
                data=file.read_bytes()
                magic={"windows-x64":b"\x64\x86","windows-arm64":b"\x64\xaa",
                       "windows-x86":b"\x4c\x01","macos-x64":b"\xcf\xfa\xed\xfe",
                       "wasm32-nuxe":b"\0asm"}.get(r['profile'],b"\x7fELF")
                assert data.startswith(magic),r
            else:assert not r["file"] and not list(folder.iterdir())
        return {r['status'] for r in rows}
    (root/'chip.nux').write_bytes(Path('chip.nux').read_bytes())
    run("object","chip.nux","all chips.o","--target","unknown","--tiny")
    assert results("all chips")=={"ok"}
    run("object","chip.nux","all chips.o","--target","unknown",ok=False)
    assert results("all chips")=={"ok"}
    (root/'partial.nux').write_text('func main(){let s=clone("hello");println(s);}')
    run("object","partial.nux","--target","unknown",ok=False)
    assert results("partial")=={"ok","failed"}
print("Multi-target output, partial failure and overwrite protection passed")
