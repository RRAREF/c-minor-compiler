# Dependencies, Sources and License Record

## 1. Project Implementation

- Language: C11
- Build system: GNU Make
- Compiler source: project-owned files under `src/`
- External backend: LLVM `llc`
- Target: `x86_64-pc-linux-gnu`

## 2. Observed Tool Versions

| Tool | Executable version | Ubuntu package version |
|---|---|---|
| GCC | 15.2.0 | 4:15.2.0-5ubuntu1 |
| GNU Make | 4.4.1 | 4.4.1-3 |
| LLVM llc | 21.1.8 | LLVM package: 1:21.1.6-71 |
| GNU Binutils (`as`, `ld`) | 2.46 | See `dpkg -s binutils` |
| Python 3 | 3.14.4 | 3.14.3-0ubuntu2 |
| Bash | 5.3.9 | Not recorded in this inspection |
| Git | 2.53.0 | 1:2.53.0-1ubuntu1.2 |

Executable and package versions are recorded separately because they do not always have identical version strings.

## 3. Official Sources

| Dependency | Official project/source |
|---|---|
| GCC | https://gcc.gnu.org/ |
| GNU Make | https://www.gnu.org/software/make/ |
| LLVM | https://llvm.org/ |
| GNU Binutils | https://www.gnu.org/software/binutils/ |
| Python | https://www.python.org/ |
| Bash | https://www.gnu.org/software/bash/ |
| Git | https://git-scm.com/ |
| Ubuntu | https://ubuntu.com/ |
| WSL | https://learn.microsoft.com/windows/wsl/ |

The installed Ubuntu packages were obtained through the Ubuntu package management environment. Exact package repository and installation history should be retained from the local APT configuration if required for submission.

Installation on Ubuntu (network needed only for this step):

    sudo apt install build-essential llvm python3 git

## Backend Version Statement (SRS EXT-004)

- SRS reference release: LLVM `llc` 23.1.3.
- Release used by this project: LLVM `llc` 21.1.8, same backend family.
- Target: `x86_64-pc-linux-gnu`.
- Compatibility evidence: `make test` and `make evidence` run the compiler with
  this release. Versions are in `docs/evidence/acceptance.versions.txt` and
  results in `docs/evidence/acceptance.test_results.txt`.
- Release 23.1.3 has not been tested.

## 4. License Information

The upstream projects publish their license terms:

| Dependency | Upstream license information |
|---|---|
| GCC | GNU GPL; GCC runtime libraries have separate runtime-library licensing terms |
| GNU Make | GNU GPL |
| LLVM | Apache License 2.0 with LLVM exceptions |
| GNU Binutils | GNU GPL |
| Python | Python Software Foundation License |
| Bash | GNU GPL |
| Git | GNU GPL |
| Ubuntu components | Individual package licenses; see each package copyright file |

The upstream license descriptions above are identification references, not a substitute for the exact license and copyright notices shipped with the installed package versions.

Local package copyright records are normally available under:

    /usr/share/doc/<package>/copyright

The installed package copyright records should be checked before final submission. The `apt-cache show` inspection performed during development did not expose a License field.

## 5. Project Source and External Libraries

The compiler source includes project-owned headers and standard C/POSIX system headers.

The source-header inspection did not identify a separately included third-party library header. This is not a complete binary dependency or license audit.

LLVM `llc` is invoked as a separate backend process. The compiler does not incorporate LLVM source code into its own source tree.

## 6. AI Assistance Disclosure

AI assistance was used during development for:
- Understanding compiler concepts and requirements
- Planning implementation stages
- Reviewing code and debugging errors
- Suggesting regression tests
- Drafting and reviewing project documentation

An AI assistant (Claude, by Anthropic) also wrote code changes that fix review
findings: IR recursion limit, output-file safety and atomic writing, diagnostic
categories and locations, parser limits and recovery, two semantic checks,
internal linkage in the backend, `tests/regression/`, `tests/acceptance/`, `tools/`, the generated
traceability mapping, and the developer report, grammar and version sections of the documentation.

The assistant also performed the inspections recorded in
`docs/requirements/inspections.txt`.

The student is responsible for the submitted source code, testing, verification and understanding of the implementation. This disclosure must follow the course and instructor policy.

## 7. Verification Notes

Before final submission:

1. Check the exact installed package copyright files.
2. Confirm the package repository/source information if required.
3. Review the final executable dependency list.
4. Record any additional third-party source or code if introduced.
5. Retain required license notices with the submitted project.

No claim is made here that a complete legal or binary license audit has been performed.
