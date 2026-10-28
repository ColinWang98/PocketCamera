Import("env")

def compact_audio_source(source):
    # Keep the pinned MP3 algorithm/tables; only reduce GCC's code expansion.
    pragma = '#pragma GCC optimize ("O3")'
    if source.count(pragma) != 1:
        raise ValueError("Unexpected pinned libmad source")
    return source.replace(pragma, '#pragma GCC optimize ("Os")')

def keep_m5_native(build_env, node):
    # M5GFX intentionally changes its base class with include order. Keep these
    # libraries at the original non-LTO boundary instead of merging their types.
    path = str(node.srcnode()).replace("\\", "/")
    if path.endswith("/ESP8266Audio/src/libmad/layer3.c"):
        from pathlib import Path
        original = Path(path)
        compact = Path(build_env.subst("$BUILD_DIR")) / "compact_audio" / "layer3.c"
        source = compact_audio_source(original.read_text())
        compact.parent.mkdir(parents=True, exist_ok=True)
        if not compact.exists() or compact.read_text() != source:
            compact.write_text(source)
        audio = build_env.Clone()
        audio.Prepend(CPPPATH=[str(original.parent)])
        return audio.Object(target=str(compact)+".o", source=str(compact))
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
