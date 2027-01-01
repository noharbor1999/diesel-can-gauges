# A-pillar gauge pod

> **PROTOTYPE, NOT TESTED IN A TRUCK.** This is a PLA test-fit version. The fit, strength, heat resistance and airbag clearance have not been proven. Have someone qualified check the design before you use it.

A 3D-printed replacement for the driver-side A-pillar trim on a 2017 Ram 3500. The grab handle is gone, and three hooded pods hold Waveshare ESP32-S3-Touch-LCD-2.1 screens.

![Preview of the gauge pod](preview.png)

## Files

| File | What it is |
|---|---|
| `ram_a_pillar_gauge_pod.step` | Full CAD model, with the screens in place |
| `lock_ring_tool.step` | CAD for the lock ring tool |
| `print/ram_a_pillar_PLA_prototype.3mf` | The full set to print, on three plates |
| `print/seam_key_test.3mf` | Short slice of the upper seam. Print this first |
| `print/screen_fit_test.3mf` | Test bezel and lock ring for one screen |
| `print/plug_fit_test.3mf` | Bolt cover plug and a test cup |
| `print/lock_ring_tool.3mf` | Twist tool for the lock rings |
| `print/glue_cradle.3mf` | Holds the three pieces face down for gluing |
| `print/body_work_stand.3mf` | Holds the pod face up for filler and sanding |
| `source/` | Editable text source (Partdown, used by Claude's 3D Builds) |

The 3MF files are set up for PLA on a Bambu Lab A1 with the Cool Plate. The screen and plug fit tests don't carry printer settings, so pick your own for those.

## How it goes together

1. The pillar prints in three pieces: bottom, middle and top.
2. A splice band bridges each seam. Set its notches over the keys inside the pillar pieces, then press it in until it clicks. Dry-fit everything before you glue.
3. Each screen loads from behind, and a lock ring twists in to hold it.
4. The upper factory bolt (M6, 10 mm head) holds the trim up. The tabs at the dash end only locate it. Snug the bolt, don't crank it, because it clamps plastic.
5. The cover plug snaps over the bolt.

## Before you put it in a vehicle

- **Airbags:** this replaces the factory trim beside the side-curtain airbag path. Read the airbag cautions in [BUILD_GUIDE.md](../BUILD_GUIDE.md#mounting-notes) first. Airbag clearance and deployment have not been checked.
- **Heat:** PLA is for test fitting only and can soften in a parked truck. The final version is planned in ASA.

## Still to do

- Test fit in the truck and fix what it shows
- Prove the seam keys in plastic
- Set the screens to lock level
- Add small seam chamfers for filler
- Release the ASA version
