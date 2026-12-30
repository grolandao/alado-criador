"""Leitor mínimo de DataTables do Palworld (UE 5.1, propriedades unversioned).

Só o necessário para ler/alterar linhas de structs simples (FName, int32, float, byte).
"""
import struct


class Package:
    def __init__(self, uasset_path, uexp_path):
        self.uasset = bytearray(open(uasset_path, "rb").read())
        self.uexp = bytearray(open(uexp_path, "rb").read())
        self._parse_summary()

    def _parse_summary(self):
        b = self.uasset
        p = 0
        tag, legacy = struct.unpack_from("<Ii", b, p); p += 8
        assert tag == 0x9E2A83C1, "não é um pacote UE"
        if legacy != -4:
            p += 4  # LegacyUE3Version
        p += 4  # FileVersionUE4
        if legacy <= -8:
            p += 4  # FileVersionUE5
        p += 4  # FileVersionLicenseeUE4
        (ncv,) = struct.unpack_from("<i", b, p); p += 4
        p += ncv * 20
        p += 4  # TotalHeaderSize
        (flen,) = struct.unpack_from("<i", b, p); p += 4
        p += flen if flen >= 0 else -flen * 2
        (self.flags, self.name_count, self.name_offset) = struct.unpack_from("<Iii", b, p)
        self.names = []
        p = self.name_offset
        for _ in range(self.name_count):
            (ln,) = struct.unpack_from("<i", b, p); p += 4
            if ln >= 0:
                s = b[p:p + ln - 1].decode("latin-1"); p += ln
            else:
                s = b[p:p + (-ln - 1) * 2].decode("utf-16-le"); p += -ln * 2
            p += 4  # hashes
            self.names.append(s)
        self.index = {n: i for i, n in enumerate(self.names)}

    def fname(self, off, buf=None):
        buf = self.uexp if buf is None else buf
        i, num = struct.unpack_from("<ii", buf, off)
        n = self.names[i] if 0 <= i < len(self.names) else f"?{i}"
        return n if num == 0 else f"{n}_{num - 1}"


def read_header(buf, p):
    """FUnversionedHeader -> (lista de (índice_propriedade, é_zero), nova posição)."""
    frags = []
    while True:
        (packed,) = struct.unpack_from("<H", buf, p); p += 2
        skip = packed & 0x7F
        has_zero = bool(packed & 0x80)
        last = bool(packed & 0x100)
        num = packed >> 9
        frags.append((skip, has_zero, num))
        if last:
            break
    zero_bits = sum(n for _, z, n in frags if z)
    zmask = []
    if zero_bits:
        if zero_bits <= 8:
            nbytes = 1
        elif zero_bits <= 16:
            nbytes = 2
        else:
            nbytes = ((zero_bits + 31) // 32) * 4
        raw = int.from_bytes(buf[p:p + nbytes], "little"); p += nbytes
        zmask = [bool(raw >> i & 1) for i in range(zero_bits)]
    props, idx, zi = [], 0, 0
    for skip, has_zero, num in frags:
        idx += skip
        for _ in range(num):
            z = False
            if has_zero:
                z = zmask[zi]; zi += 1
            props.append((idx, z))
            idx += 1
    return props, p


def read_tagged(pk, p):
    """Lê propriedades com tag até 'None'. Devolve (dict nome -> {type, off, size, value}, nova posição)."""
    b = pk.uexp
    props = {}
    while True:
        name = pk.fname(p); p += 8
        if name == "None":
            return props, p
        ptype = pk.fname(p); p += 8
        size, _array_index = struct.unpack_from("<ii", b, p); p += 8
        extra = None
        if ptype == "StructProperty":
            extra = pk.fname(p); p += 8 + 16
        elif ptype == "BoolProperty":
            extra = b[p]; p += 1
        elif ptype in ("ByteProperty", "EnumProperty"):
            extra = pk.fname(p); p += 8
        elif ptype in ("ArrayProperty", "SetProperty"):
            extra = pk.fname(p); p += 8
        elif ptype == "MapProperty":
            extra = (pk.fname(p), pk.fname(p + 8)); p += 16
        has_guid = b[p]; p += 1
        if has_guid:
            p += 16
        off = p
        if ptype == "IntProperty":
            value = struct.unpack_from("<i", b, p)[0]
        elif ptype == "FloatProperty":
            value = struct.unpack_from("<f", b, p)[0]
        elif ptype in ("NameProperty", "EnumProperty"):
            value = pk.fname(p)
        elif ptype == "BoolProperty":
            value = bool(extra)
        elif ptype == "ByteProperty":
            value = pk.fname(p) if size == 8 else b[p]
        else:
            value = None
        props[name] = {"type": ptype, "off": off, "size": size, "value": value}
        p += size


def read_datatable(pk):
    """Devolve lista de (nome_da_linha, props) de um UDataTable."""
    _obj, p = read_tagged(pk, 0)
    p += 4  # sem GUID de objeto
    (n,) = struct.unpack_from("<i", pk.uexp, p); p += 4
    rows = []
    for _ in range(n):
        rname = pk.fname(p); p += 8
        props, p = read_tagged(pk, p)
        rows.append((rname, props))
    return rows, p
