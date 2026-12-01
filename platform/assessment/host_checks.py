#!/usr/bin/env python3
"""Run existing lifecycle/panel regressions for the three selected actual cores."""
import argparse,json,subprocess,tempfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
def main():
 p=argparse.ArgumentParser()
 p.add_argument("--cc",required=True)
 p.add_argument("--output",type=Path,required=True)
 a=p.parse_args()
 result=[]
 here=ROOT/"platform/emulator"
 with tempfile.TemporaryDirectory(prefix="fm1-existing-regression-") as temp:
  for instrument,core,prefix in [("grimoire","orbit.c","grimoire"),("chronomorph","chrono.c","chrono"),("ecophon","ecophon.c","ecophon")]:
   engine=ROOT/"instruments"/instrument
   tests=sorted(engine.glob("test*.c"))+sorted(here.glob("test_"+prefix+"*.c"))
   extra=[ROOT/"companion/grimoire/session.c"] if instrument=="grimoire" else []
   for test in tests:
    fixture=[engine/"fixture.c"] if test.name=="test_memory_consumer.c" else []
    binary=Path(temp)/(instrument+"-"+test.stem)
    command=[a.cc,"-std=c11","-O2","-Wall","-Wextra","-Werror","-pedantic",
      "-fsanitize=undefined","-fno-sanitize-recover=all","-I"+str(engine),"-I"+str(here),
      str(engine/core),*[str(x) for x in extra+fixture],str(test),"-o",str(binary)]
    subprocess.run(command,check=True)
    output=subprocess.check_output([str(binary)],text=True,timeout=120)
    print(str(test.relative_to(ROOT))+": "+output.strip(),flush=True)
    result.append({"test":str(test.relative_to(ROOT)),"compiler":a.cc,"result":"PASS","output":output})
 a.output.parent.mkdir(parents=True,exist_ok=True)
 a.output.write_text(json.dumps({"tests":result,"count":len(result),"scope":"actual portable cores/panel helpers; not physical"},indent=2)+"\n")
 print(f"{len(result)} existing regressions PASS with {a.cc}")
if __name__=="__main__": main()
