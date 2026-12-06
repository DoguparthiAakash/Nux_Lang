import json,re,html,subprocess,tempfile
from pathlib import Path
sdk=Path('out/preview-21').resolve()
data=json.loads((sdk/'docs/data.js').read_text().split('=',1)[1].strip().rstrip(';'))
examples={p['id']:[html.unescape(code) for code in re.findall('<code class="nux">(.*?)</code>',p['html'],re.S)] for p in data['pages']}
with tempfile.TemporaryDirectory() as tmp:
    base=root=Path(tmp)
    def run(*args):
        p=subprocess.run([sdk/'nux.exe',*args],cwd=root,capture_output=True,text=True,timeout=60)
        assert p.returncode==0,(args,p.stdout,p.stderr)
        return p.stdout.strip()
    assert set(run('list').splitlines())=={l['name'] for l in data['libs']}
    assert Path(run('docs','--path')).is_file()
    assert 'moments' in run('search','Variance')
    run('run',sdk/'native/fields.nux')
    for page,codes in examples.items():
        if page in ('shop','library'):continue
        for code in codes:
            src=root/(page+'.nux')
            src.write_text(code)
            if page=='targets':run('object',src,'rv.o','--target','unknown','--isa','rv32i')
            else:run('run',src)
    run('new','stockcheck')
    root=base/'stockcheck'
    run('add','commerce')
    for f,c in zip(('src/main.nux','tests/order.nux'),examples['shop']):(root/f).write_text(c)
    run('check');run('test');run('build')
    assert run('run').endswith('9\n1350')
    root=base
    run('new','unitsdemo','--lib');run('new','client')
    with (base/'unitsdemo/src/lib.nux').open('a') as f:f.write('\n'+examples['library'][0])
    root=base/'client'
    run('add','unitsdemo','--path','../unitsdemo')
    (root/'src/main.nux').write_text(examples['library'][1])
    assert run('run').endswith('42')
    root=base
    run('new','orbit','--window')
    root=base/'orbit'
    run('test');run('build');run('run','target/orbit.nuxe','--headless')
print('Documentation examples, three projects, CLI search and field libraries passed')
