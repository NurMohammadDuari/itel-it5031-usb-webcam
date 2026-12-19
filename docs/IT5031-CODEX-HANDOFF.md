# IT5031 Codex handoff

This branch contains the reproducible source changes and public-safe artifacts
from the IT5031 USB-webcam investigation.

## Included

- host-side UVC tests and syntax checks;
- ARM payload/beacon build outputs;
- the exact WDS055 PAC-matched FDL1 and FDL2;
- PAC XML metadata confirming FDL1 base `0x40004000` and FDL2 base
  `0x14000000`;
- `phone-kit/load_webcam_v2.sh`, which performs only the FDL1/FDL2 RAM-loader
  stage and contains no flash, erase, repartition, or write command;
- build provenance and analysis documentation.

## Important limitation

This is not a finished webcam firmware. The stock IT5031 build does not expose
a validated UVC function. The UVC reference code is an experimental integration
scaffold and has not been proven on the phone's camera driver or USB controller.
Do not flash an unverified image.

## Deliberately excluded

Private raw firmware dumps, NV/IMEI-containing material, and unverified full
candidate images are kept on the local HDD handoff only and are not published
to this public repository.

## Verification

The host test suite reports `ALL TESTS PASSED`. The FDL hashes are recorded in
`phone-kit/CHECKSUMS.txt` and the PAC XML is included beside the loader inputs.
