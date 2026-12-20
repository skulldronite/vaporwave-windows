# Release optimization and crackling investigation

A December 18 configure ran before loading the Visual Studio environment. Compiler
detection failed and cached empty C/C++ configuration flags. A subsequent configure
found MSVC but retained those empty entries. The Release executable therefore had
link-time code generation without the normal `/O2 /Ob2 /DNDEBUG` compile options.

The failure was reproduced in an isolated minimal CMake project: retrying with the
compiler environment loaded left the Release flags empty until a fresh configure.

On 22 at 48 kHz, the affected engine occasionally exceeded its 20 ms callback budget
in Slowed mode. Local source-buffer underruns were zero and processed peaks were
within range. An optimized comparison greatly reduced callback time. This supports
missed processing deadlines as the cause of the reported crackling, independently
of network file access.

`VaporwaveReleaseChecks.cmake` now rejects Release configurations unless the
effective C and C++ flags end with `/O2` as their optimization setting. A build
dependency checks every generated C/C++ compiler command, including source/target
overrides and `CL`/`_CL_` environment flags. Resource compilation is excluded.
The check runs for direct CMake builds as well as the normal build script.

`build.release-optimization` covers empty flags, `/GL` without optimization,
an overriding `/Od`, correct `/O2`, an empty C++ cache entry and resource commands.
Use `build.ps1` to load the selected compiler environment before a fresh configure.

The repair changes build configuration only. Audio protection, tempo/pitch DSP,
the main FX Studio visualizer and user library/settings are unchanged.

## Verification

- Fresh MSVC Release configuration restored `/O2 /Ob2 /DNDEBUG` for C and C++.
- A clean rebuild completed; the guard verified all 391 C/C++ compiler commands.
- All 28 CTest suites passed, including the build guard regression suite.
- A paced headless 22 test at Slowed 0.85 speed/pitch measured a 2.347 ms median
  and 3.395 ms 95th percentile for 20 ms blocks. One scheduling outlier took
  41.929 ms; source-buffer underruns were zero. This ordinary-thread probe does
  not use the audio device thread's scheduling priority.
- A separate real-device test used the rebuilt production audio core and the same
  output format, conservative performance profile and 20 ms period configuration
  as the app. At 48 kHz it delivered 32.300 seconds over 1,619 callbacks, with
  zero deadline misses, zero source-buffer underruns and a 6.088 ms worst callback.
- The real-device result measures callback delivery, not an independent loopback
  recording or a guarantee against every driver/system scheduling interruption.
- The original 22 MP3 retained SHA-256
  `11DF4C43BC111760DF2CFD3F43F6894458EBF6E188DD2BBD72A6915AF27EE249`.
