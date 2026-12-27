"""Standard library tests; no real media, headset or user profile required."""
import hashlib
import json
from pathlib import Path
import shutil
import struct
import sys
import tempfile
import unittest

HERE = Path(__file__).resolve().parent
sys.path.insert(0,str(HERE))
import catalog as c


class CatalogueTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)/"disque été"/"packs"
        self.pack = self.root/"audio"/"test"/"1.0.0"
        self.data = self.pack/"Remastered"
        self.data.mkdir(parents=True)
        self.names = json.loads((HERE/"tracks.json").read_text())
        self.meta = c.read(HERE/"templates/audio.json")
        self.meta.update(id="test")
        for name in self.names.values():
            self.wave(self.data/name)
        self.save()

    def wave(self,path,seconds=1):
        pcm = bytes(4*44100*seconds)
        path.parent.mkdir(parents=True,exist_ok=True)
        path.write_bytes(struct.pack("<4sI4s4sIHHIIHH4sI",b"RIFF",36+len(pcm),b"WAVE",b"fmt ",
            16,1,2,44100,176400,4,16,b"data",len(pcm))+pcm)

    def save(self):
        self.meta["files"] = c.check_files(self.pack,"audio",None,None)
        (self.pack/"pack.json").write_text(json.dumps(self.meta))

    def resolve(self,platform="pcvr"):
        return c.resolve(self.root,platform,None,None)["audio"]["state"]

    def test_engines(self):
        import re
        repo = HERE.parents[1]
        for engine in ("PCVR","Quest"):
            names = re.findall(r'\{"([^"]+\.wav)"',(repo/engine/"src/platform/vr_music.inl").read_text())
            self.assertEqual(list(self.names.values()),names[:13])
            self.assertEqual("Opening/"+names[13],c.INTRO)
            self.assertEqual(len(names),14)
        self.assertEqual(self.resolve(),"ready")
        self.assertEqual(self.resolve("quest"),"ready")

    def test_incomplete(self):
        (self.data/c.JUNGLE).unlink()
        self.assertEqual(self.resolve(),"invalid")

    def test_corrupt(self):
        f=self.data/c.JUNGLE
        f.write_bytes(f.read_bytes()[:-1]+b"x")
        self.assertEqual(self.resolve(),"invalid")

    def test_bad_wave(self):
        f=self.data/c.JUNGLE
        f.write_bytes(b"bad")
        self.assertRaises(ValueError,self.save)

    def test_opening(self):
        self.wave(self.pack/c.INTRO,12)
        (self.data/c.JUNGLE).rename(self.pack/"Opening"/c.JUNGLE)
        self.save()
        self.assertEqual(self.resolve(),"ready")
        shutil.rmtree(self.data)
        self.save()
        self.assertEqual(self.resolve(),"ready")

    def test_conflict(self):
        other=self.pack.parent/"2.0.0"
        shutil.copytree(self.pack,other)
        (other/"pack.json").write_text(json.dumps(dict(self.meta,version="2.0.0")))
        self.assertEqual(self.resolve(),"conflict")
        selection=self.root/"selection.json"
        selection.write_text('{"audio":"test/2.0.0"}')
        self.assertEqual(self.resolve(),"ready")
        selection.write_text('{"audio":"original"}')
        self.assertEqual(self.resolve(),"original")

    def test_wrong_platform(self):
        self.meta["platforms"]=["quest"]
        self.save()
        self.assertEqual(self.resolve(),"invalid")
        self.assertEqual(self.resolve("quest"),"ready")

    def test_foreign_content(self):
        (self.pack/"code.ps1").write_text(" ")
        self.assertEqual(self.resolve(),"invalid")
        self.assertRaises(ValueError,self.save)

    def test_no_packs(self):
        shutil.rmtree(self.root)
        items=c.resolve(self.root,"quest",None,None)
        self.assertEqual([items[k]["state"] for k in c.TYPES],["absent","absent","reserved"])

    def test_wrong_source(self):
        meta=dict(self.meta,type="textures",requires=["classic-textures-1"],source_key="wrong")
        self.assertRaises(ValueError,c.check_header,meta,self.pack,"textures","quest","game")

    def test_invalid_json(self):
        (self.pack/"pack.json").write_text('{"type":"audio","type":"textures"}')
        self.assertEqual(self.resolve(),"invalid")

    def test_unsafe_path(self):
        self.meta["files"]["../../evil"]={}
        (self.pack/"pack.json").write_text(json.dumps(self.meta))
        self.assertEqual(self.resolve(),"invalid")


if __name__=="__main__":
    unittest.main()
