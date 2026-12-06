"""Development-only generator. Output works offline without Python or a server."""
from pathlib import Path
import html,json,re,sys
base=Path(__file__).resolve().parent
files={}
for folder in ('stdlib','../bonfort/framework'):
    for f in (base/folder).glob('*.nux'):
        assert f.stem not in files
        files[f.stem]=f
libs=[]
for line in (base/'library-index.txt').read_text().splitlines():
    if line.startswith('['):
        category=line.strip('[]')
        continue
    name,summary=line.split('|')
    source=files.pop(name).read_text(encoding='utf-8-sig')
    code=re.sub(r'#[^\n]*','',source)
    imports=re.findall(r'\buse\s+(\w+)\s*;',code)
    signatures=[' '.join(s.split()) for s in re.findall(r'^\s*((?:export\s+)?func\s+\w+[^{]+|struct\s+\w+\s*\{[^}]*\}|type\s+\w+[^;]+)',code,re.M)]
    libs.append(dict(category=category,name=name,summary=summary,source=source,imports=imports,signatures=signatures))
assert not files, files
names={lib['name'] for lib in libs}
assert all(set(lib['imports'])<=names for lib in libs)
pages=[]
def page(id,section,title,intro,body):
    blocks=[]
    for block in body.strip().split('\n\n'):
        if block.startswith('## '):blocks.append('<h2>'+block[3:]+'</h2>')
        elif block.startswith(('N\n','S\n','FILE ')):
            kind='shell' if block.startswith('S\n') else 'nux'
            text=(base/block[5:]).read_text().strip() if block.startswith('FILE ') else block[2:]
            blocks.append('<pre><code class="'+kind+'">'+html.escape(text)+'</code></pre>')
        else:blocks.append('<p>'+block+'</p>')
    pages.append(dict(id=id,section=section,title=title,intro=intro,html='\n'.join(blocks)))
for part in (base/'book.txt').read_text(encoding='utf8').strip().split('\n%%\n'):
    header,body=part.split('\n',1)
    page(*header.split('|'),body)
ids={'catalog'}|{p['id'] for p in pages}|{'lib-'+name for name in names}
assert len(ids)==len(pages)+len(names)+1
for p in pages:
    assert set(re.findall('href="#([^"]+)"',p['html']))<=ids
catalog='\n'.join('\t'.join((l['name'],l['category'],l['summary'],' '.join(l['signatures']))) for l in libs)+'\n'
data='window.NUX='+json.dumps(dict(libs=libs,pages=pages),separators=(',',':'))+';\n'
for name,content in [('data.js',data),('catalog.tsv',catalog)]:
    path=base/'docs'/name
    if '--check' in sys.argv:assert path.read_text(encoding='utf8')==content,'stale '+name
    else:path.write_text(content,encoding='utf8')
print(len(pages),'chapters,',len(libs),'modules,',sum(len(l['signatures']) for l in libs),'declarations')
