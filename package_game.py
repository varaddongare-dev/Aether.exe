"""Append the runtime assets to a statically linked Windows executable."""
import hashlib, pathlib, shutil, struct, sys
root=pathlib.Path(__file__).resolve().parent
files=sorted(p for p in (root/'assets').rglob('*') if p.is_file())
files += [root/n for n in ('city.vert','city.frag','postprocess.frag')]
digest=hashlib.sha256()
for p in files:
    digest.update(p.relative_to(root).as_posix().encode())
    with p.open('rb') as source:
        for chunk in iter(lambda: source.read(65536), b''): digest.update(chunk)
with pathlib.Path(sys.argv[1]).open('ab') as exe:
    offset=exe.tell()
    for p in files:
        name=p.relative_to(root).as_posix().encode()
        exe.write(struct.pack('<IQ',len(name),p.stat().st_size)); exe.write(name)
        with p.open('rb') as source: shutil.copyfileobj(source,exe,65536)
    exe.write(struct.pack('<8sQQII',b'AETHER01',offset,int.from_bytes(digest.digest()[:8],'little'),len(files),0))
print(f'Embedded {len(files)} runtime files; single-file build ready.')
