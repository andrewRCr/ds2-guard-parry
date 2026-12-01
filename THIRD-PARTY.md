# Third-party software

Guard Parry's source holds no one else's code. The release holds others' code only where the compiler links it into
the DLL.

- **MinGW-w64 runtime**, as shipped with llvm-mingw 20261117: the compiler links parts of it into
  `DS2_GuardParry.dll`. Some of its licenses require their notices with any binary, so the release carries the
  runtime's own notice file as `THIRD-PARTY-NOTICES.txt`, and `release.py` checks it is the toolchain's.
- **llvm-mingw** 20261117, UCRT, Linux x86_64, by Martin Storsjö: the compiler the DLL is built and tested with.
  `https://github.com/mstorsjo/llvm-mingw/releases/download/20261117/llvm-mingw-20261117-ucrt-ubuntu-22.04-x86_64.tar.xz`,
  sha256 `e7a15a49a2ea95e9…`. Not distributed. LLVM's runtime code that it links in is under the Apache 2.0 License
  with LLVM Exceptions, which needs no notice for compiled code. `release.py` checks the DLL's checksum, so another
  version needs a test in game before the pin changes.
- **Mod Engine** 0.1.16, by Katalash: required at run time, since it is what loads `DS2_GuardParry.dll`. Not
  distributed; install it separately.
- **SilkySouls2**, by borgCode (MIT): its source gave the starting points for finding the game's parry and guard
  code. None of its code is included.
