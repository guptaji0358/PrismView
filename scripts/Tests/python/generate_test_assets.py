"""Generates tiny procedural 3D test assets (GLB with animation, OBJ, STL) on demand."""

import json
import math
import pathlib
import struct
import sys


def write_animated_glb(out_path: pathlib.Path) -> None:
    """Writes a minimal valid glTF 2.0 binary (.glb) containing a colored cube and a spin animation."""
    positions = [
        # Front
        -0.5, -0.5,  0.5,   0.5, -0.5,  0.5,   0.5,  0.5,  0.5,  -0.5,  0.5,  0.5,
        # Back
         0.5, -0.5, -0.5,  -0.5, -0.5, -0.5,  -0.5,  0.5, -0.5,   0.5,  0.5, -0.5,
        # Left
        -0.5, -0.5, -0.5,  -0.5, -0.5,  0.5,  -0.5,  0.5,  0.5,  -0.5,  0.5, -0.5,
        # Right
         0.5, -0.5,  0.5,   0.5, -0.5, -0.5,   0.5,  0.5, -0.5,   0.5,  0.5,  0.5,
        # Top
        -0.5,  0.5,  0.5,   0.5,  0.5,  0.5,   0.5,  0.5, -0.5,  -0.5,  0.5, -0.5,
        # Bottom
        -0.5, -0.5, -0.5,   0.5, -0.5, -0.5,   0.5, -0.5,  0.5,  -0.5, -0.5,  0.5,
    ]
    normals = [
        0, 0, 1,  0, 0, 1,  0, 0, 1,  0, 0, 1,
        0, 0, -1, 0, 0, -1, 0, 0, -1, 0, 0, -1,
        -1, 0, 0, -1, 0, 0, -1, 0, 0, -1, 0, 0,
        1, 0, 0,  1, 0, 0,  1, 0, 0,  1, 0, 0,
        0, 1, 0,  0, 1, 0,  0, 1, 0,  0, 1, 0,
        0, -1, 0, 0, -1, 0, 0, -1, 0, 0, -1, 0,
    ]
    indices = []
    for f in range(6):
        b = f * 4
        indices.extend([b, b + 1, b + 2, b, b + 2, b + 3])

    # Rotation animation keyframes (0s -> 2s, full Y rotation)
    times = [0.0, 0.5, 1.0, 1.5, 2.0]
    quats = []
    for t in times:
        angle = (t / 2.0) * math.tau
        quats.extend([0.0, math.sin(angle * 0.5), 0.0, math.cos(angle * 0.5)])

    pos_bytes = struct.pack(f"<{len(positions)}f", *positions)
    norm_bytes = struct.pack(f"<{len(normals)}f", *normals)
    idx_bytes = struct.pack(f"<{len(indices)}H", *indices)
    time_bytes = struct.pack(f"<{len(times)}f", *times)
    quat_bytes = struct.pack(f"<{len(quats)}f", *quats)

    def pad4(b: bytes) -> bytes:
        rem = len(b) % 4
        return b + (b"\x00" * (4 - rem) if rem else b"")

    bin_chunks = [pad4(pos_bytes), pad4(norm_bytes), pad4(idx_bytes), pad4(time_bytes), pad4(quat_bytes)]
    offsets = []
    cur = 0
    for c in bin_chunks:
        offsets.append(cur)
        cur += len(c)
    bin_blob = b"".join(bin_chunks)

    gltf = {
        "asset": {"version": "2.0", "generator": "PrismView test asset generator"},
        "scene": 0,
        "scenes": [{"nodes": [0]}],
        "nodes": [{"name": "SpinningCube", "mesh": 0}],
        "materials": [
            {
                "name": "CobaltAnodized",
                "pbrMetallicRoughness": {
                    "baseColorFactor": [0.28, 0.54, 0.92, 1.0],
                    "metallicFactor": 0.45,
                    "roughnessFactor": 0.28,
                },
            }
        ],
        "meshes": [
            {
                "name": "CubeMesh",
                "primitives": [
                    {
                        "attributes": {"POSITION": 0, "NORMAL": 1},
                        "indices": 2,
                        "material": 0,
                    }
                ],
            }
        ],
        "buffers": [{"byteLength": len(bin_blob)}],
        "bufferViews": [
            {"buffer": 0, "byteOffset": offsets[0], "byteLength": len(pos_bytes)},
            {"buffer": 0, "byteOffset": offsets[1], "byteLength": len(norm_bytes)},
            {"buffer": 0, "byteOffset": offsets[2], "byteLength": len(idx_bytes)},
            {"buffer": 0, "byteOffset": offsets[3], "byteLength": len(time_bytes)},
            {"buffer": 0, "byteOffset": offsets[4], "byteLength": len(quat_bytes)},
        ],
        "accessors": [
            {"bufferView": 0, "componentType": 5126, "count": 24, "type": "VEC3", "min": [-0.5, -0.5, -0.5], "max": [0.5, 0.5, 0.5]},
            {"bufferView": 1, "componentType": 5126, "count": 24, "type": "VEC3"},
            {"bufferView": 2, "componentType": 5123, "count": 36, "type": "SCALAR"},
            {"bufferView": 3, "componentType": 5126, "count": len(times), "type": "SCALAR", "min": [0.0], "max": [2.0]},
            {"bufferView": 4, "componentType": 5126, "count": len(times), "type": "VEC4"},
        ],
        "animations": [
            {
                "name": "TurntableSpin",
                "samplers": [{"input": 3, "output": 4, "interpolation": "LINEAR"}],
                "channels": [{"sampler": 0, "target": {"node": 0, "path": "rotation"}}],
            }
        ],
    }

    json_bytes = json.dumps(gltf, separators=(",", ":")).encode("utf-8")
    pad = (4 - (len(json_bytes) % 4)) % 4
    json_bytes += b" " * pad

    total_len = 12 + 8 + len(json_bytes) + 8 + len(bin_blob)
    header = struct.pack("<III", 0x46546C67, 2, total_len)
    json_chunk = struct.pack("<II", len(json_bytes), 0x4E4F534A) + json_bytes
    bin_chunk = struct.pack("<II", len(bin_blob), 0x004E4942) + bin_blob
    out_path.write_bytes(header + json_chunk + bin_chunk)


def write_binary_stl(out_path: pathlib.Path) -> None:
    """Writes a single-triangle binary STL."""
    header = b"PrismView binary STL fixture".ljust(80, b"\x00")
    tri = struct.pack("<12fH", 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0)
    out_path.write_bytes(header + struct.pack("<I", 1) + tri)


if __name__ == "__main__":
    target_dir = pathlib.Path(sys.argv[1]) if len(sys.argv) > 1 else pathlib.Path(".")
    target_dir.mkdir(parents=True, exist_ok=True)
    write_animated_glb(target_dir / "animated_cube.glb")
    write_binary_stl(target_dir / "triangle.stl")
    print(f"Generated test assets in {target_dir}")
