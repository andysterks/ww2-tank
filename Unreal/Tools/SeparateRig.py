"""Build the loose version of a Patrol skin for the blast physics joints.

The authored limbs are already independent. The collar blends with the head
during normal animation. Only this derived mesh needs a seam there. Retain the
original bind pose, surfaces, textures and joint order. No DCC tools required.
"""
import json
import struct


def separate(source, destination):
    raw = source.read_bytes()
    magic, version, length, header, kind = struct.unpack_from("<4sIII4s", raw)
    if (magic, version, length, kind) != (b"glTF", 2, len(raw), b"JSON"):
        raise ValueError(f"Invalid character GLB {source}")
    doc = json.loads(raw[20:20+header])
    binary = bytearray(raw[28+header:])
    if struct.unpack_from("<I4s", raw, 20+header) != (len(binary), b"BIN\0"):
        raise ValueError("Expected an embedded skin buffer")
    joints = [doc["nodes"][i]["name"] for i in doc["skins"][0]["joints"]]
    mobile = [name in {"Head", "Blink", "EyeL", "EyeR"} for name in joints]

    def array(index, shape, component, fmt):
        a = doc["accessors"][index]
        view = doc["bufferViews"][a["bufferView"]]
        if (a["type"], a["componentType"]) != (shape, component) or "byteStride" in view:
            raise ValueError(f"Unexpected skin encoding in {source} at accessor {index}")
        start = view.get("byteOffset", 0) + a.get("byteOffset", 0)
        size = a["count"] * (4 if shape == "VEC4" else 1) * struct.calcsize(fmt)
        return memoryview(binary)[start:start+size].cast(fmt)

    removed = 0
    for mesh in doc["meshes"]:
        for part in mesh["primitives"]:
            attributes = part["attributes"]
            ids = array(attributes["JOINTS_0"], "VEC4", 5121, "B")
            weights = array(attributes["WEIGHTS_0"], "VEC4", 5126, "f")
            indices = array(part["indices"], "SCALAR", 5125, "I")
            side = []
            for start in range(0, len(ids), 4):
                slots = range(start, start + 4)
                head = sum(weights[i] for i in slots if mobile[ids[i]]) >= .5
                side.append(head)
                keep = sum(weights[i] for i in slots if mobile[ids[i]] == head)
                if keep <= 0:
                    raise ValueError("Unweighted vertex")
                for i in slots:
                    weights[i] = weights[i] / keep if mobile[ids[i]] == head else 0.
            # Pack the surviving triangles in place so all following views
            # retain their offsets. Never bridge two independent physics nodes.
            cursor = 0
            for i in range(0, len(indices), 3):
                a, b, c = indices[i:i+3]
                if side[a] == side[b] == side[c]:
                    indices[cursor], indices[cursor+1], indices[cursor+2] = a, b, c
                    cursor += 3
            removed += (len(indices) - cursor) // 3
            doc["accessors"][part["indices"]]["count"] = cursor
    if not removed:
        raise ValueError(f"Expected a continuous collar in {source}")
    for objects in ("nodes", "meshes", "skins"):
        for obj in doc[objects]:
            if obj.get("name") == source.stem:
                obj["name"] = destination.stem
    encoded = json.dumps(doc, separators=(",", ":")).encode("utf-8")
    encoded += b" " * (-len(encoded) % 4)
    destination.parent.mkdir(parents=True, exist_ok=True)
    with destination.open("wb") as out:
        out.write(struct.pack("<4sIII4s", magic, version, 28+len(encoded)+len(binary), len(encoded), kind))
        out.write(encoded)
        out.write(struct.pack("<I4s", len(binary), b"BIN\0"))
        out.write(binary)
    return removed
