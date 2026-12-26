"""Inspect the complete Git index, including ignored files added by force."""
import hashlib
from pathlib import Path
import re
import subprocess as sp
import sys
import json

root = Path(__file__).resolve().parents[1]
def git(*args):
    return sp.check_output(["git", *args], cwd=root)

base = "27a5e3ca00d0dc172c6c1e8db86a3bfcc4bcf5ca"
images = {p.split(b"\t")[1].decode(): p.split()[2].decode()
          for p in git("ls-tree", "-r", base, "assets/branding").splitlines()}
allowed = set("plist c cpp h hlsl metal mm java map json md sh txt py cs ps1 cmake xml properties gradle in keep gitkeep gitattributes gitignore".split())
secret = re.compile(rb"-----BEGIN (?:[A-Z0-9 ]+ )?PRIVATE KEY-----|(?:gh[pousr]_|github_pat_)[a-zA-Z0-9_]{25,}|AKIA[A-Z0-9]{16}|AIza[\w-]{35}|https?://[^/\s:@]+:[^/\s@]+@|[A-Za-z]:[\\/]Users[\\/][^\\/\s]+|(?:password|client_secret|api_key|access_token)\s*[:=]\s*['\"][^'\"]{6,}", re.I)
entries = git("ls-files","--stage","-z").split(b"\0")[:-1]
issues, inventory, binaries = [], [], []
proc = sp.Popen(["git","cat-file","--batch"], cwd=root, stdin=sp.PIPE, stdout=sp.PIPE)
for entry in entries:
    meta, name = entry.split(b"\t",1)
    mode, oid, stage = meta.decode().split()
    path = name.decode()
    proc.stdin.write((oid+"\n").encode())
    proc.stdin.flush()
    size = int(proc.stdout.readline().split()[2])
    data = proc.stdout.read(size)
    assert proc.stdout.read(1) == b"\n"
    inventory.append((path, size, hashlib.sha256(data).hexdigest()))
    if mode not in ("100644","100755") or stage!="0":
        issues.append((path,"mode"))
    if b"\0" in data:
        binaries.append(path)
        if not path.startswith("PCVR/assets/branding/") or images.get(path[5:]) != oid:
            issues.append((path,"binary"))
        continue
    if path.lower().split(".")[-1] not in allowed and Path(path).name not in ("README","LICENSE"):
        issues.append((path,"extension"))
    if secret.search(data) or re.search(rb"[A-Za-z0-9+/]{1024,}",data):
        issues.append((path,"review content"))
proc.stdin.close()
if proc.wait(): raise SystemExit("cat-file failed")
if len(sys.argv)>1:
    Path(sys.argv[1]).write_text(json.dumps(inventory,indent=2),encoding="utf-8")
print(len(inventory),"files",len(binaries),"binary files",len(issues),"alerts")
for item in issues: print(*item)
sys.exit(bool(issues))
