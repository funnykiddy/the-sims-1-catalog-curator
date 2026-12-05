# Third-party notices

The application source is provided under MPL-2.0. The following toolchain components may be linked into the prebuilt executable; their license texts are included in `licenses/`:

- LLVM libc++, libc++abi and libunwind: Apache License 2.0 with LLVM exceptions and the historical notices included in their license files.
- MinGW-w64 runtime: notices and licenses reproduced from its COPYING file.
- Zig compiler/runtime portions: MIT license and notices supplied with Zig 0.14.1.

The separately obtained Zig toolchain is not distributed in this package. Its standard compiler runtime is distinct from the application source. These licenses do not cover The Sims game content, the original SimCategorizer executable or custom objects, none of which is included.

FreeSO source was consulted as format documentation, with attribution links in the README and corresponding source comments. This application does not link to or require FreeSO.

The interaction-table references were TTAB.cs, TTAs.cs, IffFieldEncode.cs and OBJD.cs at FreeSO commit `4c6b3e8f5835b228723caea3c9f683c62f244f73`. The reader/writer and UI in this package were independently implemented. The historical blueprint MenuEditor manual was consulted for feature scope; neither its installer nor its executable is distributed.

The image exporter is independently implemented from the [W3C PNG specification](https://www.w3.org/TR/png/), [RFC 1950](https://www.rfc-editor.org/rfc/rfc1950) and [RFC 1951](https://www.rfc-editor.org/rfc/rfc1951). It does not link a third-party PNG or compression library. The supplied historical blueprint ObjectViewer manual was consulted for feature comparison; its installer and executables are not distributed.

The read-only GUID scanner uses the documented OBJD fields at the same pinned FreeSO commit. Its SHA-256 file-fingerprint implementation follows [NIST FIPS 180-4](https://csrc.nist.gov/pubs/fips/180-4/upd1/final); it is independently implemented and is not a validated cryptographic module. No third-party hashing library is linked. [Sims Object ID by Antoine Potten](https://www.antp.be/sims) inspired the scan/report workflow; its source, executable and identifier-changing routines are not included or loaded.

Inspiration credits for SimCategorizer, blueprint MenuEditor/ObjectViewer, SimOrganizer and Sims Object ID are documented in ACKNOWLEDGEMENTS.md. They are distinct from linked-code/toolchain notices: no original application executable or support DLL is bundled or loaded. Project credit is funnykiddy; coding was AI-assisted using OpenAI ChatGPT / Codex.

The guided ID repair model also consulted FreeSO's BHAV.cs, VMCreateObjectInstance.cs, VMSetToNext.cs, VMTestObjectType.cs and OBJT.cs at the same pinned commit. These supplied field/operand documentation; the repair model, Windows orchestration and comparison UI here are independently implemented. The reader does not execute those behavior scripts. Windows GUID generation uses the documented [CoCreateGuid API](https://learn.microsoft.com/en-us/windows/win32/api/combaseapi/nf-combaseapi-cocreateguid) from the already-linked Ole32 system library.


### Wall/floor format references and test inputs (1.13)

FreeSO `WorldWallProvider.cs`, `WorldFloorProvider.cs`, `SPR.cs` and `PALT.cs` were consulted at commit `4c6b3e8f5835b228723caea3c9f683c62f244f73` for STR# 0 field order, stored sprite IDs, legacy packet structure and palette layout. These are technical references to the independently implemented wall/floor readers; FreeSO's MPL-2.0 acknowledgment continues to apply.

SimWallCat by James A. Sausville inspired the wall/floor organization workflow. Its executable/readme are inspection inputs, not application components. Jendea's public wall/floor archives (https://www.jendea.com/sims1jendea.html) were read-only regression inputs. Those custom-content assets, archives and original program binaries are not included in either release package.


### Storey metadata reference (1.15)

FreeSO OBJD LevelOffset parsing and VMMultitileGroup.AddObject/position handling at commit `4c6b3e8f5835b228723caea3c9f683c62f244f73` were consulted to confirm that level offset is separate from the two-dimensional sub-index. This preview displays storeys separately and does not reproduce the game projection/simulation. The two new user-provided IFF fixtures are inspection/regression inputs and are not bundled in either release package.
