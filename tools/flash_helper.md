# Buno Flash Helper (`tools/flash_helper.md`)

## Before Flashing (Safety Rules)
1. Put physical stickers **"A"** and **"B"** on the two ESP32-S3 N16R8 boards.
2. Always use the **`COM`** USB-C port (CH343P chip) for flashing and serial monitor — **not** the native `USB` port.
3. Disconnect the 5V rail / battery pigtail before connecting the board to your laptop (`COM` port).
4. Record each board's COM port once (`COM5` for A, `COM6` for B — verify in Windows Device Manager).

## Flash Commands (Address `0x0`, Merged Binary)

```powershell
# ESP-A ("Mind")
esptool.py --chip esp32s3 -p COM_A -b 460800 write_flash 0x0 buno-mind_vX.Y.Z.bin

# ESP-B ("Body")
esptool.py --chip esp32s3 -p COM_B -b 460800 write_flash 0x0 buno-body_vX.Y.Z.bin
```

If changing firmware families (e.g., stock -> Buno):
```powershell
esptool.py --chip esp32s3 -p COM_X erase_flash
```

Serial monitor (115200 baud):
```powershell
python -m serial.tools.miniterm COM_X 115200
```
