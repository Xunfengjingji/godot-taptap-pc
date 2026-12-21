#!/usr/bin/env python
import os

env = SConscript("godot-cpp/SConstruct")

sdk_dir = os.path.abspath("tapsdk")
env.Append(CPPPATH=["src/", sdk_dir])
env.Append(LIBPATH=[sdk_dir])
env.Append(LIBS=["taptap_api"])

sources = Glob("src/*.cpp")

library = env.SharedLibrary(
    "addons/taptap_pc/bin/libtaptap_pc{}{}".format(env["suffix"], env["SHLIBSUFFIX"]),
    source=sources,
)

env.NoCache(library)
Default(library)
