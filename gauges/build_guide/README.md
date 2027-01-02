# Build guide (draft 1)

Wiring diagrams and step-by-step drawings for the three-gauge cluster: a material list, a power diagram, a hub wiring diagram and ten steps. Each step has a before picture, an after picture and a check.

- `index.html`: the guide. Open it in a browser. It needs no server. The fonts come from Google Fonts. Without a connection the browser uses its own.
- `make_guide.py`: writes `index.html`. Python 3, no dependencies. Every drawing is made there, so a pin or a wire is changed in one place.

**Status: draft.** Drawn for hub 1.4 and display 1.7. The converter, the CAN board, the EGT board and the screens' 12-wire plug are drawn from the actual parts. The hub's pin order is the standard ESP32-S3-DevKitC-1 one and has not been checked against the hub board used here. Nothing in it has been tried in the truck. The last section of the guide lists what is not checked yet.

The safety notes in [`BUILD_GUIDE.md`](../../BUILD_GUIDE.md) apply.
