"""Private source-only, sparse Git provenance handoff for QA.
No execution of the witness here. No binary, firmware, history, or credential export.
"""
import hashlib, json, pathlib, subprocess, sys, zipfile

PINS = {
    'vibeware': 'e6809bb4b91e29dd92898dbb7a6b4fb67c79c2a5',
    'cydaux': '2b96c084522a1557a3f67468a78b040e85133585',
}
EXPECTED = {
  "vibeware": {
    "instruments/voxform/voxform.c": "5733f00a82d889d63d409c43763485bfacb32fd1",
    "instruments/voxform/voxform.h": "f63cbd1df532a452e71e741f7ce8b20ba75a1d69",
    "instruments/tts_population/population.c": "648d23fd5ecfc6a2441a9db54129ced05bd4df55",
    "instruments/tts_population/population.h": "233dffb5bb70c203133a389ddfb23a9c358801df",
    "instruments/tts_population/fm1_app.h": "1aac9d07f3846de068772ebc392214a9a398065f",
    "platform/companion/population_endpoint.h": "d88e661cc2c8e61933afa075cee722419f68437e",
    "platform/companion/population_receipt.h": "ea5382b7dd956d349dd010c565b23fe2a50ae451",
    "platform/companion/population_origin.h": "0a41fc6a41868226aa1b37a3fefb978dbe6b755c",
    "platform/companion/population_wire.h": "4eb4e563753addf412816f96db8853996545cec0",
    "platform/emulator/rate.h": "5f568b0e76df2f1082c5b6c037617674c95c5629",
    "platform/companion/cyd_endpoint.c": "04fbcd4a5c760f04dddee285da02622c252b8082",
    "platform/companion/cyd_endpoint.h": "9a88162a21e8ec1255971793bc6f23a3f38b18b5",
    "README.md": "5f884ce5a13e07e87eea77b4f79a98f3435a570d",
    "docs/QUALIFICATION.md": "6621e85709e507d8ed6f8e95c1291c03a5ebc02a",
    "instruments/voxform/PROVENANCE.md": "781f3da6acef24f4e59998d26fec81e93eba5a51",
    "platform/companion/POPULATION-ENDPOINT-001.md": "049d372c102a6e66ccb22f73c0a48aac5717e3b7"
  },
  "cydaux": {
    "include/fm1/companion.hpp": "4cda53b8f42ef51c83eb848b66fcfc09ce42cfe6",
    "include/fm1/profile.hpp": "9fe4ee689ab1d4a31e33d0c76f76ff2529dca2b9",
    "include/fm1/population_observation.hpp": "ab923253cd256a4e5cbe32e300287802b48baf4c",
    "include/fm1/population_payload.hpp": "af1365cd475d7b0d51cc0824a26f64507b8e10f8",
    "include/fm1/population_session.hpp": "7aaceeced9d5c575e693b4e1946b8c80fce9f109",
    "src/companion.cpp": "71a2a5abcf0a2bf45aba8e42de931b1dfae632c2",
    "tools/population_framed_controller.cpp": "744101ca588c3e986c2ec3316dfd3e888988aaa5",
    "tools/population_framed_controller.py": "8329e1860a482148551e448e23f56f55a04eb9ad",
    "LICENSE": "aa67241fbcad88642d585472c7d89a7ec9e1788a",
    "README.md": "897bc381df8e305c6c295d53999534ff170be12d"
  }
}

def git(repo,*args, data=None):
    return subprocess.check_output(['git','-C',str(repo),*args],input=data)

def export(repo,dest,rev,expected):
    assert git(repo,'rev-parse','HEAD').decode().strip()==rev
    dest.mkdir(parents=True)
    git(dest,'init','-q','--template=','--initial-branch=handoff')
    def copy_object(sha,kind):
        raw=git(repo,'cat-file',kind,sha)
        assert git(dest,'hash-object','-w','-t',kind,'--stdin',data=raw).decode().strip()==sha
        return raw
    copy_object(rev,'commit')
    tree=git(repo,'rev-parse',rev+'^{tree}').decode().strip()
    copy_object(tree,'tree')
    manifest={}
    for name,expected_sha in sorted(expected.items()):
        p=pathlib.PurePosixPath(name)
        assert not p.is_absolute() and '..' not in p.parts and '.git' not in p.parts
        for parent in p.parents:
            if str(parent)=='.': continue
            sha=git(repo,'rev-parse',rev+':'+str(parent)).decode().strip()
            copy_object(sha,'tree')
        sha=git(repo,'rev-parse',rev+':'+name).decode().strip()
        assert sha==expected_sha,(name,sha,expected_sha)
        raw=copy_object(sha,'blob')
        path=dest/name;path.parent.mkdir(parents=True,exist_ok=True);path.write_bytes(raw)
        manifest[name]={'git_blob':sha,'sha256':hashlib.sha256(raw).hexdigest(),'size':len(raw)}
    (dest/'.git/shallow').write_text(rev+'\n')
    git(dest,'update-ref','refs/heads/handoff',rev)
    assert git(dest,'rev-parse','HEAD').decode().strip()==rev
    for name,rec in manifest.items():
        assert git(dest,'rev-parse','HEAD:'+name).decode().strip()==rec['git_blob']
        assert git(dest,'cat-file','blob','HEAD:'+name)==(dest/name).read_bytes()
    return manifest

def pack(root,archive,manifest):
    with zipfile.ZipFile(archive,'x',compression=zipfile.ZIP_DEFLATED) as z:
        for p in sorted(root.rglob('*')):
            if p.is_file(): z.write(p,p.relative_to(root).as_posix())
    with zipfile.ZipFile(archive) as z:
        assert z.testzip() is None
        for prefix,files in manifest.items():
            for name,rec in files.items():
                assert hashlib.sha256(z.read(prefix+'/'+name)).hexdigest()==rec['sha256']

if __name__=='__main__':
    assert sys.flags.optimize==0, 'must not run with optimized-away assertions'
    root=pathlib.Path('framed-source')
    source=dict(zip(PINS, map(pathlib.Path, sys.argv[1:]), strict=True))
    manifest={key:export(source[key],root/key,rev,EXPECTED[key]) for key,rev in PINS.items()}
    (root/'manifest.json').write_text(json.dumps({'pins':PINS,'files':manifest},indent=2,sort_keys=True)+'\n')
    (root/'START-HERE.txt').write_text(
        'Private QA source-only handoff: exact original commit/tree/path objects and selected source files. '
        'These are deliberately incomplete read-only Git snapshots, not full clones; do not checkout, fsck, '
        'fetch, push or use for development. Original HEAD and selected HEAD:path are verifiable; '
        'no history, binaries, firmware, credentials, or upstream modifications. Preserve license/provenance. '
        'Extract ZIP to a fresh directory, verify manifest and selected blobs against original refs, then run:\n'
        'python3 cydaux/tools/population_framed_controller.py vibeware --cc gcc > gcc.txt\n'
        'python3 cydaux/tools/population_framed_controller.py vibeware --cc clang > clang.txt\n'
        'cmp gcc.txt clang.txt\n'
        'Native only. QA owns independent execution; no USB/virtual/physical/registration or release PASS.\n')
    archive=pathlib.Path('VIBEWARE-framed-source.zip')
    pack(root,archive,manifest)
    # Verify Git provenance after ZIP extraction, not just before packaging.
    import tempfile
    with tempfile.TemporaryDirectory() as tmp:
        with zipfile.ZipFile(archive) as z: z.extractall(tmp)
        for key,rev in PINS.items():
            dest=pathlib.Path(tmp)/key
            assert git(dest,'rev-parse','HEAD').decode().strip()==rev
            for name,rec in manifest[key].items():
                assert git(dest,'rev-parse','HEAD:'+name).decode().strip()==rec['git_blob']
                assert git(dest,'cat-file','blob','HEAD:'+name)==(dest/name).read_bytes()
    print('Exact extracted source files:',sum(map(len,manifest.values())))
