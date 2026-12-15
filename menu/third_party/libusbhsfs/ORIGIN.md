# libusbhsfs in nx2-flow

The Switch 1 build of the menu (`make CONSOLE=switch1`) reads USB drives with libusbhsfs by DarkMatterCore:
https://github.com/DarkMatterCore/libusbhsfs, commit 3b897ed6a79c910aa3f13693f17b80afb802b3b5 (v0.2.10 and later).

Only its ISC-licensed part is here (LICENSE_ISC.md): `source`, `source/fatfs` and `source/sxos`, as its own Makefile builds
with `BUILD_TYPE=ISC`, so FAT32 and exFAT drives. The menu's Makefile builds these files itself. They are unchanged.
