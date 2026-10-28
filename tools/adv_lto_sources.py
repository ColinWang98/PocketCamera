Import("env")

def keep_m5_native(build_env, node):
    # M5GFX intentionally changes its base class with include order. Keep these
    # libraries at the original non-LTO boundary instead of merging their types.
    path = str(node.srcnode()).replace("\\", "/")
    # Replace only the pinned decoder object, retaining the public LGFX ABI.
    if path.endswith("/M5GFX/src/lgfx/utility/lgfx_tjpgd.c"):
        return None
    if any("/" + name + "/" in path for name in ("M5GFX", "M5Unified", "M5Cardputer")):
        native = build_env.Clone()
        native.ProcessUnFlags("-flto")
        native.Append(CCFLAGS=["-fno-lto"])
        return native.Object(node)
    return node

env.AddBuildMiddleware(keep_m5_native)
