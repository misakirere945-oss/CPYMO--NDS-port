"""Read this supplied game's XP3 resources without executing its scripts/plugins."""
import argparse
import collections
import json
import re
import struct
import zlib
from pathlib import Path

MASK = 0xFFFFFFFF


class Cxdec:
    def __init__(self, filter_path):
        text = Path(filter_path).read_text(encoding='utf-8')
        table = re.search(r'var tempBlock\s*=\s*\[(.*?)\];', text, re.S).group(1)
        raw = bytes(int(n, 16) for n in re.findall(r'0x([0-9a-fA-F]+)', table))
        assert len(raw) == 4096
        self.table = struct.unpack('<1024I', raw)
        self.programs = {}

    def rand(self):
        old = self.seed
        self.seed = (1103515245 * old + 12345) & MASK
        return (self.seed ^ (old << 16) ^ (old >> 16)) & MASK

    def push(self, n, op, *args):
        self.size += n
        if self.size > 128:
            return False
        self.code.append((op, *args))
        return True

    def first(self):
        choice = self.rand() % 3
        if choice == 2:
            self.size += 7
            if self.size > 128:
                return False
            return self.push(4, 0, self.table[self.rand() & 0x3FF])
        if choice == 1:
            self.size += 1
            if self.size > 128:
                return False
            return self.push(4, 0, self.rand())
        return self.push(2, 16)

    def stage(self, binary, depth):
        if depth == 1:
            return self.first()
        depth -= 1
        if binary and not self.push(1, 11):
            return False
        if not self.stage(bool(self.rand() & 1), depth):
            return False
        if binary:
            if not self.push(2, 1):
                return False
            if not self.stage(bool(self.rand() & 1), depth):
                return False
            choice = self.rand() % 6
            if choice == 0:
                ok = self.push(2, 3) and self.push(2, 9)
            else:
                size, op = {1:(2,9),4:(2,10),3:(3,15),2:(9,14),5:(9,13)}[choice]
                ok = self.push(size, op)
            return ok and self.push(1, 12)
        choice = self.rand() & 7
        if choice in (4,7,5,3,2,6):
            size, op = {4:(2,2),7:(2,3),5:(1,4),3:(1,5),2:(21,79),6:(13,80)}[choice]
            return self.push(size, op)
        if choice == 1:
            op = 8
        else:
            op = 6 if self.rand() & 1 else 7
        self.size += 1
        if self.size > 128:
            return False
        return self.push(4, op, self.rand())

    def program(self, index):
        if index not in self.programs:
            self.seed = index
            for depth in range(5, 0, -1):
                self.code = []
                self.size = 9
                if self.stage(True, depth) and self.size + 6 <= 128:
                    break
            self.programs[index] = self.code
        return self.programs[index]

    def execute(self, code, arg):
        a = b = 0
        stack = []
        for ins in code:
            op = ins[0]
            if op == 0: a = ins[1]
            elif op == 16: a = arg
            elif op == 1: b = a
            elif op == 2: a ^= MASK
            elif op == 3: a = -a & MASK
            elif op == 4: a = (a + 1) & MASK
            elif op == 5: a = (a - 1) & MASK
            elif op == 6: a = (a + ins[1]) & MASK
            elif op == 7: a = (a - ins[1]) & MASK
            elif op == 8: a ^= ins[1]
            elif op == 9: a = (a + b) & MASK
            elif op == 10: a = (a - b) & MASK
            elif op == 11: stack.append(b)
            elif op == 12: b = stack.pop()
            elif op == 13: a >>= b & 15
            elif op == 14: a = (a << (b & 15)) & MASK
            elif op == 15: a = (a * b) & MASK
            elif op == 80: a = self.table[a & 0x3FF]
            elif op == 79: a = ((a & 0xAAAAAAAA) >> 1) | ((a & 0x55555555) << 1)
            else: raise ValueError(op)
        return a & MASK

    def region(self, data, hash_value, offset):
        code = self.program(hash_value & 127)
        arg = hash_value >> 7
        first = self.execute(code, arg)
        second = self.execute(code, arg ^ MASK)
        key = first & 255 or 1
        key1, key2 = second >> 16, second & 65535
        if key1 == key2:
            key2 += 1
        result = bytearray(data.translate(bytes(n ^ key for n in range(256))))
        for pos, value in [(key1, (first >> 8) & 255), (key2, (first >> 16) & 255)]:
            if offset <= pos < offset + len(result):
                result[pos - offset] ^= value
        return bytes(result)

    def decrypt(self, data, hash_value):
        boundary = min(len(data), (hash_value & 0x22A) + 0x2A2)
        return self.region(data[:boundary], hash_value, 0) + self.region(data[boundary:], (hash_value >> 16) ^ hash_value, boundary)


def chunks(data):
    cursor = 0
    while cursor < len(data):
        tag, size = struct.unpack_from('<4sQ', data, cursor)
        assert cursor + 12 + size <= len(data)
        yield tag, data[cursor + 12:cursor + 12 + size]
        cursor += 12 + size


class Xp3:
    def __init__(self, path, decoder):
        self.path = Path(path)
        self.decoder = decoder
        self.entries = []
        with self.path.open('rb') as f:
            assert f.read(11) == b'XP3\r\n \n\x1a\x8bg\x01'
            offset = struct.unpack('<Q', f.read(8))[0]
            while True:
                f.seek(offset)
                flag = f.read(1)[0]
                if flag & 7 == 1:
                    compressed, original = struct.unpack('<QQ', f.read(16))
                    index = zlib.decompress(f.read(compressed))
                else:
                    original = struct.unpack('<Q', f.read(8))[0]
                    index = f.read(original)
                assert len(index) == original
                for tag, content in chunks(index):
                    if tag != b'File':
                        continue
                    record = {'archive': self.path.name}
                    for subtag, value in chunks(content):
                        if subtag == b'info':
                            flags, size, compressed_size, length = struct.unpack_from('<IQQH', value)
                            record.update(name=value[22:22 + 2*length].decode('utf-16le').replace('\\', '/'), flags=flags, size=size, compressed_size=compressed_size)
                        elif subtag == b'segm':
                            record['segments'] = [struct.unpack_from('<IQQQ', value, i) for i in range(0, len(value), 28)]
                        elif subtag == b'adlr':
                            record['adler32'] = struct.unpack('<I', value)[0]
                    self.entries.append(record)
                if not flag & 128:
                    break
                offset = struct.unpack('<Q', f.read(8))[0]

    def read(self, entry):
        values = []
        with self.path.open('rb') as f:
            for flags, offset, size, compressed in entry['segments']:
                f.seek(offset)
                b = f.read(compressed)
                if flags & 7 == 1:
                    b = zlib.decompress(b)
                assert len(b) == size
                values.append(b)
        result = b''.join(values)
        if entry['flags'] & 0x80000000:
            result = self.decoder.decrypt(result, entry['adler32'])
        assert len(result) == entry['size']
        checksum = zlib.adler32(result) & MASK
        if checksum != entry['adler32']:
            raise ValueError(f"Adler mismatch: {entry['name']} {checksum:08x} != {entry['adler32']:08x}")
        return result


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('source', type=Path)
    ap.add_argument('output', type=Path)
    ap.add_argument('--extract', choices=['scripts', 'all', 'none'], default='scripts')
    args = ap.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    decoder = Cxdec(args.source / 'xp3filter.tjs')
    inventory = []
    totals = []
    for path in sorted(args.source.glob('*.xp3')):
        xp3 = Xp3(path, decoder)
        inventory.extend(xp3.entries)
        counts = collections.Counter(Path(e['name']).suffix.lower() for e in xp3.entries)
        total = sum(e['size'] for e in xp3.entries)
        summary = {'archive':path.name,'entries':len(xp3.entries),'bytes':total,'extensions':dict(counts)}
        totals.append(summary)
        print(json.dumps(summary,ensure_ascii=False), flush=True)
        for entry in xp3.entries:
            ext = Path(entry['name']).suffix.lower()
            selected = args.extract == 'all' or (args.extract == 'scripts' and ext in ['.ks','.tjs','.txt','.csv','.sdt','.scn','.json','.ini','.asd','.sd','.gc','.ttd','.tla','.ksc','.sli'])
            if not selected:
                continue
            rel = Path(entry['name'])
            assert not rel.is_absolute() and '..' not in rel.parts
            target = args.output / path.stem / rel
            target.parent.mkdir(parents=True, exist_ok=True)
            data = xp3.read(entry)
            target.write_bytes(data)
    (args.output / 'inventory.json').write_text(json.dumps(inventory,ensure_ascii=False,indent=2),encoding='utf-8')
    (args.output / 'summary.json').write_text(json.dumps(totals,ensure_ascii=False,indent=2),encoding='utf-8')


if __name__ == '__main__':
    main()
