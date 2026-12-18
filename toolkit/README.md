# IT5031 camera toolkit

Read-only developer toolkit for the itel IT5031 investigation. It does not
flash firmware, write NV data, claim USB interfaces, reset devices, or send
vendor commands.

```sh
python3 -m venv .venv
. .venv/bin/activate
pip install -e .
it5031-camera audit /media/mint/HDD2/itel-research/analysis/first4m/user.bin
it5031-camera list
it5031-camera watch --seconds 120
```

`1782:4d04` means the legacy SCI camera identity was detected. `1782:4d00`
is the Spreadtrum boot/download identity. Charging or U-Disk alone is not a
camera stream; the toolkit deliberately reports that distinction.
