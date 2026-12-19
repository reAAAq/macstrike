"""Read Source v49 UI model meshes and their embedded animation tracks.

Offsets and layouts follow public/studio.h and public/optimize.h. Source's
on-disk structs use 32-bit pointers even when the client is arm64.
"""
import math
import struct

import numpy as np


def integer(data, offset):
    return struct.unpack_from("<i", data, offset)[0]


def string(data, offset):
    return data[offset:data.index(0, offset)].decode("ascii").replace("\\", "/").lower()


def table(data, offset, stride, base=0):
    count, start = struct.unpack_from("<ii", data, base + offset)
    start += base
    if count < 0 or start < 0 or start + count*stride > len(data):
        raise ValueError(f"Bad table at {base + offset}")
    return range(start, start + count*stride, stride)


class Studio:
    def __init__(self, data):
        if data[:4] != b"IDST" or integer(data, 4) != 49:
            raise ValueError("Expected studio MDL version 49")
        self.data = data
        bones = list(table(data, 156, 216))
        self.names = [string(data, i + integer(data, i)) for i in bones]
        self.parents = [integer(data, i+4) for i in bones]
        self.base = np.array([struct.unpack_from("<28f", data, i+32) for i in bones])
        self.inverse = np.tile(np.eye(4), (len(bones), 1, 1))
        self.inverse[:, :3] = self.base[:, 16:28].reshape((-1, 3, 4))

    def materials(self, archive):
        data = self.data
        dirs = [string(data, integer(data, i)) for i in table(data, 212, 4)]
        for i in table(data, 204, 64):
            name = string(data, i+integer(data, i))
            yield next((key for folder in dirs
                        if (key := f"materials/{folder}{name}.vmt") in archive.index), None)

    def mesh(self, vvd, vtx):
        """Assemble the first model in each bodygroup, highest detail LOD."""
        data = self.data
        if not (vvd[:4] == b"IDSV" and vvd[8:12] == data[8:12] == vtx[16:20]):
            raise ValueError("Mismatched MDL/VVD/VTX")
        count = integer(vvd, 16)
        if not 0 < count < 1_000_000:
            raise ValueError("Invalid vertex count")
        vertices = np.frombuffer(vvd, "<f4", count*12, integer(vvd, 56)).reshape(count, 12).copy()
        vertices[:, 3] = vertices[:, 3].copy().view("<u4") & 0xffffff
        fixups = [struct.unpack_from("<iii", vvd, i) for i in table(vvd, 48, 12)]
        if fixups:
            vertices = np.concatenate([vertices[start:start+n] for _, start, n in fixups])
        if len(vertices) != count or not np.isfinite(vertices).all():
            raise ValueError("Invalid VVD vertex data")
        meshes = []
        for body, part in zip(table(data, 232, 16), table(vtx, 28, 8)):
            model = body + integer(data, body+12)
            lod = table(vtx, 0, 12, table(vtx, 0, 8, part)[0])[0]
            for material, mesh in zip(table(data, 72, 116, model), table(vtx, 0, 9, lod)):
                base = integer(data, model+84)//48 + integer(data, material+12)
                groups = []
                for group in table(vtx, 0, 33, mesh):
                    n, offset, nidx, indices = struct.unpack_from("<4i", vtx, group)
                    ids = np.ndarray((n,), "<u2", vtx, group+offset+4, strides=(9,))
                    idx = np.frombuffer(vtx, "<u2", nidx, group+indices)
                    for strip in table(vtx, 16, 35, group):
                        length, start = struct.unpack_from("<ii", vtx, strip)
                        if not vtx[strip+18] & 1 or length % 3:
                            raise ValueError("Only triangle-list strips supported")
                        groups.append(ids[idx[start:start+length]].astype("<u4")+base)
                if groups:
                    faces = np.concatenate(groups)
                    if faces.max() >= count:
                        raise ValueError("Bad vertex index")
                    meshes.append((integer(data, material), faces))
        return vertices, meshes

    def skin(self, animation, world):
        """Source bone merge. Unmatched child bones retain their local bind pose."""
        merged = []
        by_name = {name: i for i, name in enumerate(animation.names)}
        for i, (name, parent) in enumerate(zip(self.names, self.parents)):
            if name in by_name:
                transform = world[:, by_name[name]] @ self.inverse[i]
            elif parent >= 0:
                transform = merged[parent]
            else:
                transform = np.tile(np.eye(4), (len(world), 1, 1))
            merged.append(transform)
        return np.stack(merged, axis=1)[:, :, :3].astype("<f4")


def channel(data, pos, n):
    values = []
    while len(values) < n:
        valid, total = struct.unpack_from("<BB", data, pos)
        if not 0 < valid <= total:
            raise ValueError("Bad studio animation run")
        values.extend(struct.unpack_from(f"<{valid}h", data, pos+2))
        values.extend([values[-1]]*(total-valid))
        pos += 2+valid*2
    return np.asarray(values[:n])


def quaternion(data, pos, wide):
    if wide:
        bits = struct.unpack_from("<Q", data, pos)[0]
        x, y, z = [(((bits >> (i*21)) & 0x1fffff) - 1048576)/1048576.5 for i in range(3)]
        sign = bits >> 63
    else:
        a, b, c = struct.unpack_from("<3H", data, pos)
        x, y, z = (a-32768)/32768.5, (b-32768)/32768.5, ((c & 0x7fff)-16384)/16384.5
        sign = c >> 15
    return x, y, z, (-1 if sign else 1)*math.sqrt(max(0, 1-x*x-y*y-z*z))


def rotations(q):
    x, y, z, w = (q / np.linalg.norm(q, axis=-1, keepdims=True)).transpose(2, 0, 1)
    return np.stack((1-2*(y*y+z*z), 2*(x*y-z*w), 2*(x*z+y*w),
                     2*(x*y+z*w), 1-2*(x*x+z*z), 2*(y*z-x*w),
                     2*(x*z-y*w), 2*(y*z+x*w), 1-2*(x*x+y*y)), -1).reshape((*x.shape, 3, 3))


class Animations(Studio):
    def clips(self):
        data = self.data
        return {string(data, i + integer(data, i+4)).lstrip("@"): i for i in table(data, 180, 100)}

    def sample(self, name, stride=2):
        data = self.data
        desc = self.clips()[name]
        fps, flags, frames = struct.unpack_from("<fii", data, desc+8)
        sections, span = struct.unpack_from("<ii", data, desc+80)
        if not 0 < frames <= 4096 or not fps or flags & 0x40:
            raise ValueError(f"Unsupported frame animation {name}")
        samples = []
        for start in range(0, frames, span or frames):
            size = min(frames-start, span or frames)
            offset = sections + start//span*8 if span else 52
            block, relative = struct.unpack_from("<ii", data, desc+offset)
            if block:
                raise ValueError("External ANI is unavailable")
            samples.append(self.section(desc+relative, size))
        return fps/stride, np.concatenate(samples)[::stride]

    def section(self, pos, frames):
        data = self.data
        base = self.base
        xyz = np.tile(base[:, :3], (frames, 1, 1))
        quat = np.tile(base[:, 3:7], (frames, 1, 1))
        for _ in self.names:
            bone, flags, step = struct.unpack_from("<BBH", data, pos)
            if bone == 255:
                break
            if flags & 0x10:
                raise ValueError("Expected an absolute UI animation")
            cursor = pos + 4
            if flags & 8:
                angles = np.tile(base[bone, 7:10], (frames, 1))
                for axis, off in enumerate(struct.unpack_from("<3H", data, cursor)):
                    if off:
                        angles[:, axis] += channel(data, cursor+off, frames)*base[bone, 13+axis]
                x, y, z = np.sin(angles.T/2)
                a, b, c = np.cos(angles.T/2)
                quat[:, bone] = np.stack((x*b*c-a*y*z, a*y*c+x*b*z, a*b*z-x*y*c, a*b*c+x*y*z), -1)
            elif flags & 34:
                quat[:, bone] = quaternion(data, cursor, flags & 32)
            if flags & 4:
                cursor += 6 if flags & 8 else 0
                for axis, off in enumerate(struct.unpack_from("<3H", data, cursor)):
                    if off:
                        xyz[:, bone, axis] += channel(data, cursor+off, frames)*base[bone, 10+axis]
            elif flags & 1:
                cursor += 6 if flags & 2 else 8 if flags & 32 else 0
                xyz[:, bone] = struct.unpack_from("<3e", data, cursor)
            if not step:
                break
            pos += step
        world = np.tile(np.eye(4), (frames, len(self.names), 1, 1))
        world[:, :, :3, :3] = rotations(quat)
        world[:, :, :3, 3] = xyz
        for bone, parent in enumerate(self.parents):
            if parent >= 0:
                world[:, bone] = world[:, parent] @ world[:, bone]
        return world
