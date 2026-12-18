"""#1753 experiment: list the build targets of the CMake File API reply minus the named ones."""
import glob
import json
import os
import sys

build, excluded = sys.argv[1], set(sys.argv[2:])
reply = os.path.join(build, ".cmake", "api", "v1", "reply")
index = json.load(open(sorted(glob.glob(os.path.join(reply, "index-*.json")))[-1], encoding="utf-8"))
model = next(o for o in index["objects"] if o["kind"] == "codemodel")
codemodel = json.load(open(os.path.join(reply, model["jsonFile"]), encoding="utf-8"))
names = []
for target in codemodel["configurations"][0]["targets"]:
    detail = json.load(open(os.path.join(reply, target["jsonFile"]), encoding="utf-8"))
    if detail["type"] in ("EXECUTABLE", "STATIC_LIBRARY") and target["name"] not in excluded:
        names.append(target["name"])
print(" ".join(sorted(names)))
