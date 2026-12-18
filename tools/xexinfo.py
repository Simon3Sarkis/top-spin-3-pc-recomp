"""Print an XEX2 header: execution info (title/media ID, version), libraries, import counts, flags.
xexinfo.py <default.xex> [--imports]"""
import struct, sys

KEYS = {0x00040006: "execution_info", 0x000183FF: "execution_info?", 0x00010100: "entry_point",
        0x00010201: "image_base", 0x000103FF: "import_libraries", 0x000200FF: "static_libraries",
        0x00030000: "system_flags", 0x00040310: "game_ratings", 0x000080FF: "xbox360_logo",
        0x00018002: "tls_info", 0x00020104: "default_stack_size", 0x00020401: "default_heap_size",
        0x00028002: "default_fs_cache", 0x00040404: "lan_key", 0x000183FF: "title_workspace",
        0x00040201: "system_flags", 0x00E10402: "multidisc_media_ids", 0x00E10302: "alt_title_ids",
        0x00010001: "original_base", 0x00020200: "game_region?", 0x000003FF: "resource_info",
        0x000005FF: "file_format_info", 0x000080FF: "bounding_path", 0x00008105: "device_id",
        0x00010001: "orig_base", 0x00040006: "execution_info", 0x00008002: "delta_patch_descriptor"}


def main():
    d = open(sys.argv[1], "rb").read()
    magic, modflags, pe_off, _, sec_off, nhdr = struct.unpack_from(">4sIIIII", d, 0)
    print(f"magic={magic} module_flags={modflags:08X} pe_data_offset=0x{pe_off:X} headers={nhdr}")
    for i in range(nhdr):
        key, val = struct.unpack_from(">II", d, 24 + 8 * i)
        name = KEYS.get(key, "?")
        print(f"  key {key:08X} {name:22} value/offset {val:08X}")
        if key == 0x00040006:
            mid, ver, base_ver, tid, plat, etype, disc, ndisc, savegame = struct.unpack_from(">IIIIBBBBI", d, val)
            v = lambda x: f"{x >> 28}.{(x >> 24) & 15}.{(x >> 8) & 0xFFFF}.{x & 0xFF}"
            print(f"     media_id={mid:08X} version={v(ver)} base={v(base_ver)} title_id={tid:08X} "
                  f"platform={plat} exec_type={etype} disc={disc}/{ndisc} savegame_id={savegame:08X}")
        if key == 0x000200FF:
            size = struct.unpack_from(">I", d, val)[0]
            for o in range(val + 4, val + size, 16):
                nm = d[o:o + 8].rstrip(b"\0").decode()
                a, b, c, e = struct.unpack_from(">HHHH", d, o + 8)
                print(f"     lib {nm:10} {a}.{b}.{c}.{e & 0x7FFF}")
        if key == 0x00030000 or key == 0x00040201:
            pass
        if key == 0x00010100:
            print(f"     entry={val:08X}")
        if key == 0x000103FF:
            size, strsize, count = struct.unpack_from(">III", d, val)
            strs = d[val + 12: val + 12 + strsize].split(b"\0")
            names = [s.decode() for s in strs if s]
            o = val + 12 + strsize
            for _ in range(count):
                lsize = struct.unpack_from(">I", d, o)[0]
                ver, minver, nameidx, nrec = struct.unpack_from(">IIHH", d, o + 0x1C)
                v = lambda x: f"{x >> 28}.{(x >> 24) & 15}.{(x >> 8) & 0xFFFF}.{x & 0xFF}"
                print(f"     import lib {names[nameidx]:14} v{v(ver)} records={nrec}")
                o += lsize
        if key in (0x00E10402,):
            pass
    sec = d[sec_off:sec_off + 0x200]
    hdr_size, img_size = struct.unpack_from(">II", sec, 0)
    load_addr = struct.unpack_from(">I", sec, 0x110)[0]
    region = struct.unpack_from(">I", sec, 0x178)[0]
    media_flags = struct.unpack_from(">I", sec, 0x17C)[0]
    print(f"security: image_size={img_size:X} load_address={load_addr:08X} game_regions={region:08X} "
          f"allowed_media={media_flags:08X}")


if __name__ == "__main__":
    main()
