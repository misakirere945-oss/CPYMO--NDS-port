"""NMS1 streamed animation writer and strict independent verifier. AGPL-3.0-or-later."""
import hashlib
import struct
import zlib
from fractions import Fraction
from pathlib import Path

import numpy as np
import lz4.block

HEADER = struct.Struct('<4sHH7I')
ENTRY = struct.Struct('<4I')


def sampling(intro_ms, loop_ms=0, fps=12):
    """Sample each phase at 12 Hz, preserving exact original phase endpoints."""
    duration = (intro_ms + loop_ms) * 1000
    assert duration > 0
    times = set()
    for start, length in ((0, intro_ms), (intro_ms, loop_ms)):
        n = 0
        while Fraction(n * 1000, fps) < length:
            times.add(start * 1000 + round(Fraction(n * 1000000, fps)))
            n += 1
    return sorted(times), duration, intro_ms * 1000 if loop_ms else duration


def rgb555(image):
    rgb = np.asarray(image.convert('RGB'), dtype=np.uint16)
    packed = 0x8000 | (rgb[:, :, 0] >> 3) | ((rgb[:, :, 1] >> 3) << 5) | ((rgb[:, :, 2] >> 3) << 10)
    return packed.astype('<u2').tobytes()


def write(path, frames, times, duration_us, loop_start_us, transition_us=0, fps=12):
    path = Path(path)
    frames = iter(frames)
    unique, chunks, entries, hashes = {}, [], [], []
    offset = HEADER.size + len(times) * ENTRY.size
    size = None
    for time in times:
        image = next(frames)
        if size is None:
            size = image.size
            assert 0 < size[0] <= 256 and 0 < size[1] <= 192
        assert image.size == size
        raw = rgb555(image)
        digest = hashlib.sha256(raw).hexdigest()
        hashes.append(digest)
        if digest not in unique:
            packed = lz4.block.compress(raw, mode='high_compression', compression=12, store_size=False)
            data = packed if len(packed) < len(raw) else raw
            unique[digest] = offset, len(data), zlib.adler32(raw)
            chunks.append(data)
            offset += len(data)
        entries.append((*unique[digest], time))
    assert next(frames, None) is None
    index = b''.join(ENTRY.pack(*e) for e in entries)
    header = HEADER.pack(b'NMS1', *size, fps, len(times), duration_us, loop_start_us, transition_us, 0, zlib.adler32(index))
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(header + index + b''.join(chunks))
    result = verify(path)
    assert result['frame_sha256'] == hashes
    return result


def verify(path):
    data = Path(path).read_bytes()
    magic, w, h, fps, count, duration, loop, transition, flags, crc = HEADER.unpack_from(data)
    assert magic == b'NMS1' and 0 < w <= 256 and 0 < h <= 192
    assert 0 < fps <= 30 and 0 < count <= 18000 and 0 <= loop <= duration and 0 <= transition <= duration and not flags
    index = data[HEADER.size:HEADER.size + count * ENTRY.size]
    assert len(index) == count * ENTRY.size and zlib.adler32(index) == crc
    times, hashes, unique = [], [], set()
    for offset, length, checksum, time in ENTRY.iter_unpack(index):
        assert HEADER.size + len(index) <= offset <= len(data) - length and 0 < length <= w * h * 2
        assert 0 <= time < duration and (time > times[-1] if times else time == 0)
        packed = data[offset:offset+length]
        raw = packed if length == w*h*2 else lz4.block.decompress(packed, uncompressed_size=w*h*2)
        assert len(raw) == w*h*2 and zlib.adler32(raw) == checksum
        assert np.all(np.frombuffer(raw, dtype='<u2') & 0x8000)
        hashes.append(hashlib.sha256(raw).hexdigest())
        times.append(time)
        unique.add(offset)
    return {'file':str(path), 'bytes':len(data), 'sha256':hashlib.sha256(data).hexdigest(),
            'size':[w,h], 'fps':fps, 'frames':count, 'duration_us':duration, 'loop_start_us':loop,
            'transition_us':transition, 'unique_frames':len(unique), 'times_us':times, 'frame_sha256':hashes}
