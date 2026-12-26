# Notice

What the MIT licence in `LICENSE` covers, and what it does not:

* It covers the project's own work: the source code written for this project in src/, the tools and the documentation.
* src/jpeg/ holds the Independent JPEG Group's JPEG library, release 6, unmodified except for the files src/jpeg/README-SDW.md and src/jpeg/jconfig.h. The IJG files are under the IJG's own terms, stated in src/jpeg/README, not under this licence. This software is based in part on the work of the Independent JPEG Group.
* SDL3 (zlib licence) and Dear ImGui (MIT licence) are downloaded by the build and are under their own licences.
* Sheep, Dog 'n' Wolf itself - its program, its data and its assets - belongs to its rights holders. The source in src/ reproduces the game's program, and it contains the game's own data tables and strings written out as initialisers. This licence grants no rights to the game; you need your own copy of it to build and play anything here.
* The experimental files in `src/vr/` include an adapted copy of SDL's official
  `testgpu_spinning_cube_xr.c` and its generated shader headers, pinned to SDL
  commit `817e5aa174d66b3c88259efd140c743a703e7a35`. They retain SDL's zlib
  licence and copyright notice; the project's MIT licence does not replace it.
