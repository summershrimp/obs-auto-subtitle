#!/usr/bin/env python3
"""Load and initialize an OBS module in the actual OS-specific OBS 33.0.3 libobs.

Use the GUI smoke separately to prove that the OBS plugin manager discovers the
installed layout. This test does not require hardware graphics, a server, a
camera, or cloud speech credentials.
"""
import argparse
import ctypes as C
import os
from pathlib import Path
import tempfile

P = C.c_void_p
S = C.c_char_p
B = C.c_bool
I = C.c_int


def declare(dll, name, result, *arguments):
    fn = getattr(dll, name)
    fn.restype = result
    fn.argtypes = arguments
    return fn


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--libobs", type=Path, required=True)
    parser.add_argument("--module", type=Path, required=True)
    parser.add_argument("--source-id", required=True)
    parser.add_argument("--locale", default="en-US")
    parser.add_argument("--expected-version", default="33.0.3")
    a = parser.parse_args()
    libpath = a.libobs.resolve(strict=True)
    plugin = a.module.resolve(strict=True)
    data = plugin.parent / "data"
    if not data.is_dir() or not (data / "locale").is_dir():
        raise SystemExit(f"Missing packaged data/locale: {data}")
    # Keep the handles open until after obs_shutdown() unloads the plugin.
    locations = []
    if os.name == "nt":
        locations = [os.add_dll_directory(str(p)) for p in (libpath.parent, plugin.parent)]
    try:
        obs = C.CDLL(str(libpath))
        get_version = declare(obs, "obs_get_version_string", S)
        version = get_version().decode("utf-8")
        if not (version == a.expected_version or version.startswith(a.expected_version + "-")):
            raise RuntimeError(f"Unexpected libobs version: {version}")
        startup = declare(obs, "obs_startup", B, S, S, P)
        shutdown = declare(obs, "obs_shutdown", None)
        open_module = declare(obs, "obs_open_module", I, C.POINTER(P), S, S)
        init_module = declare(obs, "obs_init_module", B, P)
        owner = declare(obs, "obs_source_get_module", P, S)
        display_name = declare(obs, "obs_source_get_display_name", S, S)
        post_load = declare(obs, "obs_post_load_modules", None)
        with tempfile.TemporaryDirectory(prefix="obs33-smoke-") as tmp:
            if not startup(a.locale.encode(), Path(tmp).as_posix().encode(), None):
                raise RuntimeError("obs_startup failed")
            try:
                handle = P()
                res = open_module(C.byref(handle), plugin.as_posix().encode(), data.as_posix().encode())
                if res != 0 or not handle:
                    raise RuntimeError(f"obs_open_module({plugin.name}) returned {res}")
                if not init_module(handle):
                    raise RuntimeError(f"obs_init_module({plugin.name}) failed")
                post_load()
                source_id = a.source_id.encode()
                if owner(source_id) != handle.value:
                    raise RuntimeError(f"{a.source_id} is not registered by {plugin.name}")
                name = display_name(source_id)
                if not name:
                    raise RuntimeError(f"{a.source_id} returned no display name")
                print(f"PASS: OBS {version} initialized {plugin.name} and registered "
                      f"{a.source_id} ({name.decode('utf-8')})", flush=True)
            finally:
                shutdown()
    finally:
        for location in reversed(locations):
            location.close()


if __name__ == "__main__":
    main()
