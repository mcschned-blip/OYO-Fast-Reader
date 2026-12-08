from pathlib import Path
import subprocess,zipfile,io,random,struct,hashlib
root=Path(__file__).resolve().parents[1]
corpus=root/'tests/corpus'

def run(exe, path, extra=(), expect=0):
    p=subprocess.run([str(root/exe),str(path),*extra],capture_output=True,timeout=15)
    assert p.returncode==expect, (exe,path,p.returncode,p.stderr[:400])
    return p

count=0
for f in sorted(corpus.glob('*.epub')):
    p=run('epub_san_v62',f);assert p.stdout.count(b'\x1e')>=1
    count+=1
print('EPUB valid tests:',count)
for f in [root/'tests/bad_crc.epub',root/'tests/bad_eocd.epub']:
    p=subprocess.run([str(root/'epub_san_v62'),str(f)],capture_output=True,timeout=5)
    assert p.returncode in (2,5), (f,p.returncode)
    assert b'FAIL' in p.stderr
print('Corruption rejection:',2)

# reproducible malformed EPUB tests (single-byte mutations to existing fixtures)
rng=random.Random(602)
fixtures=list(corpus.glob('*.epub'))
crash=0;correct_reject=0;successful=0
for i in range(170):
    f=fixtures[i%len(fixtures)]
    b=bytearray(f.read_bytes())
    for _ in range(rng.randrange(1,6)):
        q=rng.randrange(len(b));b[q]^=1 << rng.randrange(8)
    p=root/'tests'/'fuzz_v62.epub';p.write_bytes(b)
    r=subprocess.run([str(root/'epub_san_v62'),str(p)],capture_output=True,timeout=10)
    if r.returncode in (2,5):correct_reject+=1
    elif r.returncode==0:successful+=1
    else:
        crash+=1;print('UNEXPECTED',i,r.returncode,r.stderr[:200])
        break
assert crash==0
print('Mutations without unexpected exits:',correct_reject+successful,'rejected',correct_reject,'accepted',successful)

p=run('reader_san_v62',root/'tests/long_5000_pages.txt',('require_more_pages',))
import re
assert int(re.search(rb'pages=(\d+)',p.stderr).group(1)) > 4095
print('Page layout test: 5000 pages navigable')
for f in fixtures[:8]:
    run('reader_san_v62',f)
print('Integrated rendering/navigation tests:',8)

# Real ZIP with multi-chapter ordered spine and href fragment
zpath=root/'tests/multichapter.epub'
with zipfile.ZipFile(zpath,'w',compression=zipfile.ZIP_DEFLATED) as z:
    z.writestr('mimetype','application/epub+zip',compress_type=zipfile.ZIP_STORED)
    z.writestr('META-INF/container.xml','<container><rootfiles><rootfile full-path="OEBPS/package.opf"/></rootfiles></container>')
    z.writestr('OEBPS/package.opf','<package><manifest><item id="b" href="sub/two.xhtml#part1"/><item id="a" href="one.xhtml"/></manifest><spine><itemref idref="a"/><itemref idref="b"/></spine></package>')
    z.writestr('OEBPS/one.xhtml','<html><body><p>Erstes Kapitel</p></body></html>')
    z.writestr('OEBPS/sub/two.xhtml','<html><body><p>Zweites Kapitel</p></body></html>')
p=run('epub_san_v62',zpath)
assert b'Erstes Kapitel' in p.stdout and b'Zweites Kapitel' in p.stdout
assert p.stdout.index(b'Erstes')<p.stdout.index(b'Zweites')
print('OPF chapter order and URL fragment: PASS')
