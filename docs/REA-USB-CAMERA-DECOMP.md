# REA targeted USB/camera decompilation

Target: `analysis/first4m/user.bin`, SHA-256
`b42b66928ff31e5f52b1f7de154ba46f05cd446bba6e7773416a2a0d1e605e6b`.
Analysis used REA/Ghidra and Kuna-compatible local decompilation. No target
bytes were changed.

## Findings

`sub_20ec88( a0 )` is only a one-word state setter:

```c
void sub_20ec88(unsigned int a0) {
    *(unsigned int *)(dat_20eec8 + 0xc) = a0;
}
```

It is not a webcam implementation and is not, by itself, a safe patch point.

`sub_2942a()` reads a state at `dat_29744 + 0x18`. For state `3` it calls
`sub_29280(0)` and then writes the result through `sub_20ec88`; for state `4`
it calls `sub_20f8b4()`. Other states skip both branches. This is a state
machine/UI transition, not proof that state 3 or 4 is PC Camera.

`sub_29280(0)` calls `sub_20f7c8(0)`. That function rejects existing internal
states `2` and `6`, calls `sub_20ef9a()` to prepare a storage/USB-like context,
then calls `sub_20f20c(...)`; failure returns `0x17`. On success it stores a
handle and sets an internal flag. No camera frame callback, USB video endpoint,
or camera format appears in this call chain.

`sub_20f8b4()` builds a 512-byte temporary buffer, reads a value from the
internal context, and calls `sub_1e74c2(...)`. This is a text/configuration or
display-style operation; it does not expose a frame buffer or USB streaming
loop.

The REA/Ghidra kernel analysis found only these USB service strings:

- `USB Detect Timer` at `0x8718`
- `USB VBUS semaphore` at `0x8738`
- `T_USB_VBUS_HANDLER` at `0x875c`
- `T_USBSERVICE_HANDLER` at `0xf308`

REA readback at `0xf308` shows a handler label followed by table-like values
and a pointer `0x042cf1bc`; this confirms the kernel delegates USB work to an
external table/region, but it does not identify a camera function.

## Patch decision

No safe webcam patch is justified from this call chain. Changing
`sub_20ec88`, forcing state `3`, or replacing the PC Camera resource would at
most alter UI/state handling; it would not add the missing camera transport.
The exact remaining proof required for a firmware patch is a discovered
camera-specific USB handler/table and a frame-format path connected to the
camera capture code.
