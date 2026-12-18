# IT5031 second-dump comparison

Both reads are 4 MiB and came from the same connected SC6531E device.

| Artifact | SHA-256 |
|---|---|
| `it5031-first4m.bin` | `14b843ec08023f14c7c7041a7b78151d3b7ce422102077d5b5614e9e458449c7` |
| `it5031-second-read.bin` | `5d94b1d2c9b20ae873cef93df7fe321dae0c4cd809c17594b933634f0dd0b10d` |

The complete hashes differ, but the executable/firmware area through offset
`0x3b0000` is byte-for-byte identical: `3,866,624` of `3,866,624` bytes match.
There is one differing byte in `0x3b0000–0x3bffff`, 207 differing bytes in
`0x3c0000–0x3cffff`, and 78,229 differing bytes in `0x3d0000–0x3fffff`.

This localizes the changes to the tail/resource/NV area rather than the code
regions used by the USB/camera analysis. The second dump therefore confirms
that the analyzed executable firmware is stable; the differing tail should be
treated as dynamic/private data and must not be used as a patch source.

The second dump was obtained with a read-only `read_flash` operation. No write,
erase, NV modification, or flash operation was performed.
