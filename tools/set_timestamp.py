"""Set the link timestamp of a PE file (file header + export directory), in place.

VC6 link.exe always writes the current time, so the build sets the original one afterwards.

Usage: python tools/set_timestamp.py <file.dll> <hex timestamp>
"""
import struct
import sys


def main():
    path, timestamp = sys.argv[1], int(sys.argv[2], 16)
    data = bytearray(open(path, 'rb').read())
    pe = struct.unpack_from('<I', data, 0x3c)[0]
    optional = pe + 24
    struct.pack_into('<I', data, pe + 8, timestamp)
    export_rva = struct.unpack_from('<I', data, optional + 96)[0]
    if export_rva:
        count = struct.unpack_from('<H', data, pe + 6)[0]
        table = optional + struct.unpack_from('<H', data, pe + 20)[0]
        for i in range(count):
            virtual_size, address, raw_size, raw_pointer = struct.unpack_from('<IIII', data, table + i * 40 + 8)
            if address <= export_rva < address + max(virtual_size, raw_size):
                struct.pack_into('<I', data, export_rva - address + raw_pointer + 4, timestamp)
    if struct.unpack_from('<I', data, optional + 64)[0]:
        sys.exit('PE checksum is set - it would need to be recomputed, not handled')
    open(path, 'wb').write(data)


if __name__ == '__main__':
    main()
