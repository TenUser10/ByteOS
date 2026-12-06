import os
import struct

SECTOR = 2048
img_path = "byteos.img"
iso_path = "byteos.iso"

with open(img_path, "rb") as f:
    img_data = f.read()

img_sectors = (len(img_data) + SECTOR - 1) // SECTOR
img_padded = img_data.ljust(img_sectors * SECTOR, b"\x00")

vol_desc_lba = 16
boot_cat_lba = 17
boot_img_lba = 18
total_sectors = boot_img_lba + img_sectors + 1

def pad_sector(b):
    return b.ljust(SECTOR, b"\x00")

pvd = bytearray(SECTOR)
pvd[0] = 1
pvd[1:6] = b"CD001"
pvd[6] = 1
pvd[8:40] = b"BYTEOS                          "
pvd[40:72] = b"BYTEOS                          "
pvd[80:84] = struct.pack("<I", total_sectors)
pvd[84:88] = struct.pack(">I", total_sectors)
pvd[120:124] = struct.pack("<H", 1)
pvd[124:128] = struct.pack(">H", 1)
pvd[128:132] = struct.pack("<H", 1)
pvd[132:136] = struct.pack(">H", 1)
pvd[136:140] = struct.pack("<H", SECTOR)
pvd[140:144] = struct.pack(">H", SECTOR)
pvd[190:192] = struct.pack("<H", 1)
pvd[192:194] = struct.pack(">H", 1)

br = bytearray(SECTOR)
br[0] = 0
br[1:6] = b"CD001"
br[6] = 1
br[7:39] = b"EL TORITO SPECIFICATION".ljust(32, b"\x00")
br[71:75] = struct.pack("<I", boot_cat_lba)

term = bytearray(SECTOR)
term[0] = 255
term[1:6] = b"CD001"
term[6] = 1

cat = bytearray(SECTOR)
cat[0] = 0x01
cat[1] = 0x00
cat[28:30] = b"\x55\xAA"
cat[32] = 0x88
cat[33] = 0x00
cat[34:36] = struct.pack("<H", 0)
cat[36] = 0x00
cat[37:39] = struct.pack("<H", 4)
cat[40:44] = struct.pack("<I", boot_img_lba)

with open(iso_path, "wb") as f:
    f.write(b"\x00" * (vol_desc_lba * SECTOR))
    f.write(pad_sector(pvd))
    f.write(pad_sector(br))
    f.write(pad_sector(term))
    f.write(pad_sector(cat))
    f.write(img_padded)
    f.write(b"\x00" * SECTOR)