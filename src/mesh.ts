import * as T from 'three'
export type V = [number, number, number]
export type Color = number | T.Color
const col = new T.Color()
export const tint = (c: Color, k: number) => new T.Color(c).multiplyScalar(k)
const box = new T.BoxGeometry().toNonIndexed()
const shapes = new Map<string, T.BufferGeometry>()
function cached(key: string, creator: () => T.BufferGeometry) {
  if (!shapes.has(key)) {
    let g = creator()
    if (g.index) g = g.toNonIndexed()
    shapes.set(key, g)
  }
  return shapes.get(key)!
}
const mat = new T.Matrix4(),
  vec = new T.Vector3(),
  sz = new T.Vector3(),
  q = new T.Quaternion(),
  rot = new T.Euler()
export const paint = new T.MeshStandardMaterial({
  vertexColors: true,
  flatShading: true,
  roughness: 0.82,
  metalness: 0.09,
  side: T.DoubleSide,
})
// Planar noise in model space keeps dust and paint wear attached to the
// hull as the turret rotates and the tank drives.
const grain = document.createElement('canvas')
grain.width = grain.height = 256
const brush = grain.getContext('2d')!
brush.fillStyle = '#fafafa'
brush.fillRect(0, 0, 256, 256)
let seed = 341
const roll = () => {
  seed = (seed * 16807) % 2147483647
  return seed / 2147483647
}
for (let i = 0; i < 4100; i++) {
  const x = roll() * 256,
    y = roll() * 256,
    size = 0.8 + roll() ** 6 * 5
  brush.fillStyle = 'rgba(67,54,33,' + roll() * 0.24 + ')'
  brush.fillRect(x, y, size, size * 0.68)
}
const patina = new T.CanvasTexture(grain)
patina.wrapS = patina.wrapT = T.RepeatWrapping
paint.map = patina
paint.onBeforeCompile = (shader) => {
  shader.vertexShader = shader.vertexShader.replace(
    '#include <uv_vertex>',
    `
 #include <uv_vertex>
 vMapUv=(position.xz+vec2(position.y*.74,position.y*.46))*.79;
 `
  )
}
export const matte = new T.MeshLambertMaterial({
  vertexColors: true,
  flatShading: true,
  side: T.DoubleSide,
})
export class Batch {
  pos: number[] = []
  rgb: number[] = []
  tri(a: V, b: V, c: V, color: Color) {
    this.pos.push(...a, ...b, ...c)
    col.set(color)
    for (let k = 0; k < 3; k++) this.rgb.push(col.r, col.g, col.b)
  }
  quad(a: V, b: V, c: V, d: V, color: Color) {
    this.tri(a, b, c, color)
    this.tri(a, c, d, color)
  }
  add(
    g: T.BufferGeometry,
    c: Color,
    x: number,
    y: number,
    z: number,
    w = 1,
    h = 1,
    d = 1,
    rx = 0,
    ry = 0,
    rz = 0
  ) {
    mat.compose(vec.set(x, y, z), q.setFromEuler(rot.set(rx, ry, rz, 'YXZ')), sz.set(w, h, d))
    const p = g.getAttribute('position'),
      colors = g.getAttribute('color')
    col.set(c)
    for (let i = 0; i < p.count; i++) {
      vec.fromBufferAttribute(p, i).applyMatrix4(mat)
      this.pos.push(vec.x, vec.y, vec.z)
      if (colors) this.rgb.push(col.r * colors.getX(i), col.g * colors.getY(i), col.b * colors.getZ(i))
      else this.rgb.push(col.r, col.g, col.b)
    }
  }
  box(c: Color, x: number, y: number, z: number, w: number, h: number, d: number, rx = 0, ry = 0, rz = 0) {
    this.add(box, c, x, y, z, w, h, d, rx, ry, rz)
  }
  cyl(
    c: Color,
    x: number,
    y: number,
    z: number,
    r: number,
    h: number,
    segments = 12,
    rx = 0,
    rz = 0,
    taper = 1
  ) {
    this.add(
      cached('c' + segments + '-' + taper, () => new T.CylinderGeometry(taper, 1, 1, segments)),
      c,
      x,
      y,
      z,
      r,
      h,
      r,
      rx,
      0,
      rz
    )
  }
  rock(
    c: Color,
    x: number,
    y: number,
    z: number,
    w: number,
    h: number,
    d: number,
    rx = 0,
    ry = 0,
    rz = 0,
    detail = 0
  ) {
    this.add(
      cached('r' + detail, () => new T.DodecahedronGeometry(1, detail)),
      c,
      x,
      y,
      z,
      w,
      h,
      d,
      rx,
      ry,
      rz
    )
  }
  beam(c: Color, a: V, b: V, r: number, r2 = r, sides = 6) {
    const start = new T.Vector3(...a),
      end = new T.Vector3(...b),
      dir = end.clone().sub(start)
    const m = start.lerp(end, 0.5),
      e = new T.Euler().setFromQuaternion(
        new T.Quaternion().setFromUnitVectors(new T.Vector3(0, 1, 0), dir.clone().normalize()),
        'YXZ'
      )
    const taper = Math.round((20 * r2) / r) / 20
    this.add(
      cached('c' + sides + '-' + taper, () => new T.CylinderGeometry(taper, 1, 1, sides)),
      c,
      m.x,
      m.y,
      m.z,
      r,
      dir.length(),
      r,
      e.x,
      e.y,
      e.z
    )
  }
  // Loft around a stack of chamfered rectangular sections (height, width, depth, z, corner).
  loft(c: Color, sections: number[][]) {
    let prev: V[] = []
    for (const [y, w, d, z, b] of sections) {
      const x = w / 2,
        f = z - d / 2,
        r = z + d / 2
      const ring: V[] = [
        [-x + b, y, f],
        [x - b, y, f],
        [x, y, f + b],
        [x, y, r - b],
        [x - b, y, r],
        [-x + b, y, r],
        [-x, y, r - b],
        [-x, y, f + b],
      ]
      if (prev.length)
        for (let i = 0; i < 8; i++) {
          const j = (i + 1) % 8
          this.quad(prev[i], ring[i], ring[j], prev[j], c)
        }
      prev = ring
    }
    for (let i = 1; i < 7; i++) this.tri(prev[0], prev[i + 1], prev[i], c)
  }
  geo() {
    const g = new T.BufferGeometry()
    g.setAttribute('position', new T.Float32BufferAttribute(this.pos, 3))
    g.setAttribute('color', new T.Float32BufferAttribute(this.rgb, 3))
    g.computeVertexNormals()
    return g
  }
  mesh(material: T.Material = paint) {
    const m = new T.Mesh(this.geo(), material)
    m.castShadow = m.receiveShadow = true
    return m
  }
}
