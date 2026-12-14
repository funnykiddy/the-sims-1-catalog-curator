# Dynamic object previews

## Prerelease6 development

The renderer checks the selected state across every stored view and tile. It decodes each referenced dynamic frame once per inspection, ignoring transparent frames. A tile with exactly one visible sprite resource starts with that layer enabled. If several are possible on the same tile, they start hidden. The Layers menu lets users choose by tile and SPR2 resource. These are estimates. Curator does not execute game scripts or require a game installation.

The canopy bed has two separate head tiles. Each references one visible pillow resource in each of its four states. The embedded catalog image matches the primary definition’s catalog ID even though another catalog bitmap appears first in the file. The browser and editor use this matching image for the thumbnail. The viewer draws sprites independently.

Some original SPR2 version 1000 resources contain a zero-by-zero placeholder with flags 7, palette marker 0xa3a3, zero offsets and only an end packet. Read-only object previews accept this exact record. Truncated records, unexpected packets and one-sided zero dimensions still fail validation.

Preview choices never feed the IFF writer. Saving a catalog thumbnail still uses the stricter static path, including its checks for dynamic layers and malformed frames. A separately exported image may include manual choices.

## Game-style rendering

The original Maxis object-format documentation describes an object's initialization entry point, behavior-script scopes and behavior-selected graphic states. A DGRP describes one graphical state of one tile, and the current graphic state plus the base graphic selects the DGRP to render. Global/semi-global behavior resources can live outside the custom object's own IFF.

FreeSO, an independent engine implementation with TS1 support, provides a concrete example of a state-aware thumbnail pipeline:

1. Its thumbnail control creates a temporary VM/world and an out-of-world object instance.
2. Object creation initializes the multi-tile group. Entity initialization invokes Init and the dynamic multi-tile entry point.
3. Object state contains dynamic sprite visibility flags. The DGRP renderer draws static sprites and only those dynamic sprites whose corresponding flags are set.
4. Its object-thumbnail renderer combines the initialized object components and tile positions into an image.

This is useful implementation evidence. It is not a claim that the current closed-source Sims Legacy executable has been fully decompiled or that its thumbnail output has been reproduced pixel-for-pixel.

## What the native editor needs

Following the same approach is possible, but requires more than accepting a nonzero dynamic-sprite count. It needs a bounded object-state evaluator: resolve the initialization entry point, interpret the relevant BHAV instructions and subroutine calls, read constants and shared resources, and obtain the resulting graphic state and dynamic-layer flags for each tile. Some objects also need their global or semi-global game resources.

Simply drawing every visible dynamic sprite can combine mutually exclusive states, while hiding them all can omit parts. The thumbnail writer refuses those cases. An existing embedded catalog image may still be displayed by the main grid.

## Finding in the supplied bed

`hsbedtimebed.iff` contains one primary definition and three drawable tile definitions. Its top tile declares dynamic sprites 6000–6002, but all twelve frames of each resource are 1 × 1 and fully transparent. No assignment of visibility flags can change their pixels. The old blanket rejection of a nonzero dynamic count was too strict.

The new validator follows references in the selected DGRP set across all directions and zooms and fully decodes the relevant dynamic frames. If every referenced dynamic frame is empty, or the range is unused in that set, ordinary stored-sprite rendering can proceed without guessing flags. The thumbnail writer still rejects visible, missing or malformed dynamic frames. This is a generic content check, not a filename/GUID exception for this bed.

The viewer also exposes common stored graphic indices across the object's tiles. For this bed, the labels identify made, sleeping, unmade and ready sets. Ready/unmade use the same visible sprite data. This is a read-only graphics browser rather than simulated game state. Default catalog saving continues to use state 0.

Tests cover all 48 bed state/direction/zoom combinations, synthetic visible/empty/unused layers, malformed frames, state bounds, thumbnail-resource preservation and unchanged source bytes. No game initialization interpreter was added or claimed in this release.

Any future script evaluation should operate on temporary in-memory object state, with instruction/call/object budgets and explicit handling of unsupported instructions. It should not modify source IFFs while viewing or require injecting code into Sims.exe.

## Primary references inspected

- [Jamie Doornbos / Maxis, Object file format in The Sims](https://donhopkins.com/home/TheSimsDesignDocuments/ObjectFileFormat.pdf): OBJf, BHAV, GLOB and DGRP sections.
- [FreeSO UIThumbnailRenderer](https://github.com/riperiperi/FreeSO/blob/master/TSOClient/FSO.IDE/Common/UIThumbnailRenderer.cs): temporary VM, object instance and GetObjectThumb.
- [FreeSO VMEntity](https://github.com/riperiperi/FreeSO/blob/master/TSOClient/tso.simantics/Entities/VMEntity.cs): Init and dynamic sprite flags.
- [FreeSO DGRPRenderer](https://github.com/riperiperi/FreeSO/blob/master/TSOClient/tso.world/Utils/DGRPRenderer.cs): dynamic sprite visibility filtering.

The linked source was inspected as a reference. No FreeSO VM or additional game content is bundled or loaded by this release.
