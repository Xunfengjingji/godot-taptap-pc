#!/usr/bin/env python
import os
import sys

env = SConscript("godot-cpp/SConstruct")

sdk_dir = os.path.abspath("tapsdk")
env.Append(CPPPATH=["src/", sdk_dir])
env.Append(LIBPATH=[sdk_dir])
env.Append(LIBS=["taptap_api"])

sources = Glob("src/*.cpp")

target_name = "libtaptap_pc.{}.{}.{}".format(
    env["platform"], env["target"], env["arch"]
)
out_path = os.path.join("addons", "taptap_pc", "bin", target_name)

library = env.SharedLibrary(out_path, source=sources)
Default(library)
