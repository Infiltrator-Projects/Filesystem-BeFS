# Filesystem-BeFS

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

BeOS File System (BeFS), distinct from UnixWare BFS. This repository is the designated independent implementation home for InfiltratorOS. **Independent read-only Common V2 development provider. v0.1.1 runtime release published.**

## 2. On-disk architecture and invariants

Interpret native byte order, inode records, B+trees, direct and indirect datastream block runs and extended attributes. Check run arithmetic against allocation geometry before reading. The initial reader implements the subset described below.

## 3. Common V2 implementation and capabilities

Native clean BeFS reader with both byte orders, validated allocation bitmap, direct, indirect and bounded double-indirect datastreams, native directory B+tree, label and metadata, and link reading. Hosted and import-free firmware targets share the engine. The descriptor exposes CORE probe, mount/unmount, stat, list and read; VOLUME query and label retrieval; METADATA mode retrieval and readlink; and ALLOCATION map. Allocation mapping is read-only and does not advertise relocation.

## 4. Integrity, mutation, allocation and recovery

Mutation, formatting, check/repair and DEFRAG map/plan/execute/verify/recover require format-specific allocation and ordering invariants, exclusive writable host access and demonstrated interruption recovery. Until qualified, reject them before writing. Preserve native disk semantics and do not add a kernel or FUSE fallback as an alternative filesystem authority.

## 5. Build, installation and release

The target installation is `/System/Filesystems/BEFS.so` and `/System/Resources/Documentation/Filesystem-BeFS.pdf`. [v0.1.1 runtime release](https://github.com/Infiltrator-Projects/Filesystem-BeFS/releases/tag/v0.1.1) contains the portable amd64 DEB and native RUN. Publication is distinct from qualification of additional features. GitHub generates the source archive. With pinned Common headers under Libraries, use `make check` and `make carrier` for development. These are not installable releases.

## 6. Qualification and limitations

[Passing hosted, freestanding and sanitizer CI](https://github.com/Infiltrator-Projects/Filesystem-BeFS/actions/runs/45972578631) at `cc977bd41e14a90de1435140f8cfa674affa7a9d`. Constructed fixtures qualify the tested subset; real BeOS/Haiku media, journal replay, full cross-object ownership, indexed attributes, long-link oracle tests and signed boot remain outstanding. Mutation remains unqualified; runtime publication is recorded separately.

## 7. Technical references and provenance

- [Technical reference (PDF)](docs/BeFS.pdf) — original-format technical reference  and [PDF stream source](docs/BeFS.pdfstreams); not an operational manual.

- [Pinned central source baseline](https://github.com/Infiltrator-Projects/Filesystems/tree/101026021d9088d80b7f0f472d9061f0e2c688a3/native/filesystems/befs)
- [Native design](native/filesystems/befs/DESIGN.md)
- [Migration and qualification plan](MIGRATION_STATUS.md)
- [Original-format reference source](docs/BeFS.pdfstreams) and [PDF](docs/BeFS.pdf)
- [Project philosophy](docs/PHILOSOPHY.md)
- [Common ABI](https://github.com/Infiltrator-Projects/Libraries)

Preserve inherited notices and licences on source extraction; new project-authored code uses GPL-3.0-or-later. The [technical reference](docs/BeFS-TECHNICAL-REFERENCE.md) expands original-format research. Production installation requires separately verified release evidence. Central code or test results are not evidence of an independent provider.
