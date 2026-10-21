Import("env")
# The Arduino framework appends -fno-lto; override only after its setup.
env.Replace(LINKFLAGS=[flag for flag in env["LINKFLAGS"] if flag != "-fno-lto"])
env.Append(LINKFLAGS=["-flto", "-fuse-linker-plugin"])
