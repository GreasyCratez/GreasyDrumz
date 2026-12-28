#!/usr/bin/env python3
"""Builds and runs tests/dsp_test.cpp with the SDK's zig."""
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
PROJ = os.path.dirname(HERE)
SDK = os.path.abspath(os.environ.get("MPC_SDK") or os.path.join(PROJ, "..", ".."))


def compiler():
    for py in (os.path.join(SDK, ".sdk-tools", "zigenv", "Scripts", "python.exe"),
               os.path.join(SDK, ".sdk-tools", "zigenv", "bin", "python")):
        if os.path.isfile(py):
            return [py, "-m", "ziglang", "c++"]
    sys.exit("No zig in %s/.sdk-tools" % SDK)


def main():
    cxx = compiler()
    os.makedirs(os.path.join(PROJ, "build"), exist_ok=True)
    exe = os.path.join(PROJ, "build", "dsp_test" + (".exe" if os.name == "nt" else ""))
    subprocess.check_call(cxx + ["-std=c++17", "-O2", "-Wall", "-Wextra", "-Wshadow", "-Werror",
                                 "-I" + os.path.join(PROJ, "src"),
                                 "-I" + os.path.join(SDK, "framework"),
                                 os.path.join(PROJ, "tests", "dsp_test.cpp"), "-o", exe])
    if subprocess.call([exe]):
        sys.exit(1)
    pad = exe.replace("dsp_test", "pad_test")
    subprocess.check_call(cxx + ["-std=c++17", "-O2", "-I" + os.path.join(PROJ, "src"),
                                 "-I" + os.path.join(SDK, "framework"),
                                 os.path.join(PROJ, "tests", "pad_test.cpp"), "-o", pad])
    env = dict(os.environ, MPC_PLUGIN_FOLDER=os.path.join(PROJ, "build"))
    sys.exit(subprocess.call([pad], env=env))


if __name__ == "__main__":
    main()
