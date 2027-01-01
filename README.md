# Filesystem-BeFS

## Offline engineering handbook

The [Be File System handbook](docs/BeFS.pdf) explores **Block runs and indexed directories**. Its 36 pages include a worked image, annotated source, field tables, I/O traces, recovery exercises and a linked index.

The lab pins the provider source at [984222c8b4db](https://github.com/Infiltrator-Projects/Filesystem-BeFS/tree/984222c8b4dba7bc235591cc0f1dcdd7286e9732). It exercises the stated geometry. The project’s qualification limits still apply.

Save the original PDF and extract the attached `workshop.zip`. With the Linux development tools listed in the lab, run these commands from the checkout root using a fresh study directory.

```sh
mkdir study
pdfdetach -save 1 -o study/workshop.zip docs/BeFS.pdf
cd study
unzip -q workshop.zip
sh run.sh
python3 construct.py empty
python3 construct.py example
cmp example.img specimen.img
```

The Python constructors use the recorded sector placements for this example. The separate compiled exercise calculates the layout through the formatter. Both work on new regular files without network access. See `START.txt` and `ORIGIN` in the attachment for prerequisites and source revisions.

## Mandatory original operating-system compatibility

**Modern implementation; original filesystem behaviour; complete native compatibility.** This is a binding engineering requirement for this provider, not a claim that qualification is already complete.

- The authoritative target is the original on-disk format and the original operating system(s) for each supported historical version and variant. Use original specifications, manuals, reference implementations and observed original-system behaviour; a modern driver or utility is an independent oracle, not a substitute for the original system.
- Media created or modified by the Common V2 provider must be recognised and usable by the original system, and original-system media must be usable by the provider. Verify bidirectional creation, reading, writing, modification, remounting and native checking/repair wherever applicable. For non-file formats, apply the equivalent native lifecycle and semantics.
- Preserve native signatures, structures, allocation rules, metadata, names, limits, feature flags, ordering, recovery semantics and variant boundaries. Implement every applicable original feature; do not invent unsupported features or silently substitute another format. Default to the original-compatible profile; later legitimate native variants must be explicitly selected where necessary.
- Better algorithms, caching, memory management, indexing, allocation and defragmentation are encouraged only when their externally observable behaviour and resulting media remain fully compatible. No private on-disk journals, reserved-field markers, proprietary extensions or modernised format semantics. Do not consume reserved space contrary to original rules.
- The production implementation remains the canonical Common V2 shared object; no kernel VFS/FUSE, external formatter or alternate production engine may substitute for it. External implementations may be used as independent test oracles only.
- Qualification must include original-system interoperability on genuine hardware or an authentic original OS running in emulation/virtualisation, including both media origins, native limits and variants, and applicable native recovery/maintenance. Record OS/version, geometry, exact source revision, operations, evidence and limitations. Modern-tool exchange, internal tests, packaging, and publication are separate evidence; none alone establishes original-system parity. Never weaken tests or report unsupported operations as successful.
- Treat any discovered incompatibility as a defect, even after a stable release. Keep implementation completion, original-system interoperability and release status distinct; explicitly record unverified scope and do not claim full compatibility before it is demonstrated.


## 1. Purpose and format scope

BeOS File System (BeFS), distinct from UnixWare BFS. This repository is the designated independent implementation home for InfiltratorOS. One Common V2 driver serves Boot and the operating system.

## 2. On-disk architecture and invariants

Interpret native byte order, inode records, B+trees, direct and indirect datastream block runs and extended attributes. Check run arithmetic against allocation geometry before reading. The initial reader implements the subset described below.

## 3. Common V2 implementation and capabilities

Native clean BeFS reader with both byte orders, validated allocation bitmap, direct, indirect and bounded double-indirect datastreams, native directory B+tree, label and metadata, and link reading. The driver also exposes allocation mapping, offline format, regular-file create, write, rename, truncate and remove, integrity checking, relocation and pending log recovery.

## 4. Integrity, mutation, allocation and recovery

The offline writer accepts little-endian volumes with 4096-byte blocks in whole 128 MiB allocation groups up to 2 GiB, a single root B+tree leaf, contiguous inode slots, and no attribute indices. It supports up to 32 regular files subject to leaf space and twelve direct runs per file. Each write or relocation copies changed data into free space. The driver checks ownership of every block, writes a native run array and metadata after-images, publishes the log, installs the home blocks, then closes the log. Each phase ends in a durable flush. Only an exact, validated pending transaction can be replayed through DEFRAG recovery.

Mounting arbitrary foreign volumes writable, general journal replay, indexed attributes, subdirectory mutation and general repair remain outside this profile. Bad log targets, contradictory bitmaps and unowned allocations stop writable access. Use an exclusive host for changes. The reader retains the larger range of clean layouts.

## 5. Build, installation and release

The target installation is `/System/Libraries/Filesystems/BeFS.so` and `/System/Resources/Manuals/Filesystems/BeFS.pdf`. Both the portable DEB and native RUN use the same provider sources.

## 6. Qualification and limitations

Run `make check` with the pinned Common headers under Libraries. Tests include both byte orders for reading, 512 and 4096-byte sectors for writing, four interrupted flushes per sector size, two pending replays, damaged log and bitmap rejection and exact file comparisons. CI also checks the two recovered files with GRUB as an independent test tool. The installation contains a single freestanding BEFS.so. Original BeOS and Haiku interchange, arbitrary power cuts during a sector write, and physical firmware boot remain unverified.

## 7. Technical references and provenance

- [Technical reference (PDF)](docs/BeFS.pdf) — original-format technical reference  and [PDF stream source](docs/BeFS.pdfstreams); not an operational manual.

- [Pinned central source baseline](https://github.com/Infiltrator-Projects/Filesystems/tree/101026021d9088d80b7f0f472d9061f0e2c688a3/native/filesystems/befs)
- [Native design](native/filesystems/befs/DESIGN.md)
- [Migration and qualification plan](MIGRATION_STATUS.md)
- [Earlier compact edition drawing source](docs/BeFS.pdfstreams) and [PDF](docs/BeFS.pdf)
- [Project philosophy](docs/PHILOSOPHY.md)
- [Common ABI](https://github.com/Infiltrator-Projects/Libraries)

Preserve inherited notices and licences on source extraction; new project-authored code uses GPL-3.0-or-later. The [technical reference](docs/BeFS-TECHNICAL-REFERENCE.md) expands original-format research. Production installation requires separately verified release evidence. Central code or test results are not evidence of an independent provider.
