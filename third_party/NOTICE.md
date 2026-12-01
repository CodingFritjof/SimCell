# Dependencies and algorithm attribution

- **nlohmann/json 3.12.0**, Niels Lohmann and contributors, MIT. CMake downloads
  the release archive with a pinned SHA-256. The archive contains `LICENSE.MIT`.
  https://github.com/nlohmann/json/releases/tag/v3.12.0
- The **PCG XSH-RR 64/32** step and two-word initialization in
  `src/core/runtime.cpp` adapt the minimal reference implementation,
  Copyright 2014 Melissa O'Neill, Apache License 2.0.
  This adaptation uses explicit state references, no global generator, and a
  separately specified Box-Muller transform. The license is reproduced in
  [PCG-LICENSE.txt](PCG-LICENSE.txt).
  https://github.com/imneme/pcg-c-basic
  https://www.pcg-random.org/using-pcg-c-basic.html

Neither JSON parsing nor a third-party engine is invoked in the simulation step.
