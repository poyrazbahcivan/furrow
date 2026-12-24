# 0007. One C++17 core for firmware, simulator and browser

**Context.** Claims made from a simulator are worthless if the simulator runs different code from the machine.

**Decision.** Estimation, planning and control live in `core/` as portable C++17 with no OS dependency. The same sources build for the ESP32-S3, the native simulator and the test suite, and are compiled to WebAssembly with zig for the website and the ops console.

**Consequences.** CI checks that the WebAssembly build plans exactly the same path as native (1185.461 m both) and runs equivalently (coverage delta 0.0006). Visitors run the real code, not an animation.

**Status.** Accepted.
