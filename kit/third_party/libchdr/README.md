# libchdr

Reads disc images packed as CHD. From https://github.com/rtissera/libchdr, commit 3dad6387529d84abf76ec71629c20752b561fa9b: the same library and commit that RPCS3 uses (https://github.com/RPCS3/rpcs3/pull/19459). Only `launcher/src/chd.c` calls it.

The files are unchanged but for their line ends. Left out: tests, build files, the assembler parts of the LZMA SDK, and the other FLAC decoder (Apache 2.0, not used). `all.c` is ours: it makes everything one unit. With it come:

| Part | Licence |
|---|---|
| libchdr | BSD 3-Clause, `LICENSE.txt`; parts Copyright Aaron Giles (MAME), in the heads of the files |
| LZMA SDK 26.02, `deps/lzma-26.02` | public domain |
| miniz 3.1.2, `deps/miniz-3.1.2` | MIT, in the head of `miniz.c` |
| zstd 1.5.7, only the unpacking, `deps/zstd-1.5.7` | BSD 3-Clause, `LICENSE.txt` there |
| dr_flac, `include/dr_libs` | public domain or MIT No Attribution, at the end of the file |

A finished package of a port carries all of these texts in `launcher/packaging/licenses/libchdr.txt`.
