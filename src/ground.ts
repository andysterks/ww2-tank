import * as T from 'three'
import terrain from '../assets/terrain.webp'
import {
  angle,
  bank,
  bridge,
  clamp,
  creek,
  dist,
  height,
  offset,
  road,
  size,
  specs,
  wetness,
  type Point,
} from './data.ts'
import type { Battle, Crater, Unit } from './sim.ts'

const texSize = 1536,
  scale = texSize / size,
  segments = 352
const coord = (x: number) => Math.round((x + size * 0.5) * scale)

// A persistent field texture. Red is tire impressions, green is canopy coverage
// at treetop height for inexpensive reflected silhouettes in puddles and water.
class Field {
  data = new Uint8Array(texSize * texSize * 4)
  tex = new T.DataTexture(this.data, texSize, texSize, T.RGBAFormat)
  last = new Map<Unit, Point>()
  constructor() {
    this.tex.minFilter = this.tex.magFilter = T.LinearFilter
  }
  reset(game: Battle) {
    this.last.clear()
    this.data.fill(0)
    for (const o of game.props.items) {
      if (o.kind !== 'pine' && o.kind !== 'oak') continue
      const cx = coord(o.x),
        cz = coord(o.z),
        r = Math.round((o.kind === 'oak' ? 3.3 : 2.09) * o.scale * scale)
      for (let j = -r; j <= r; j++) {
        const w = Math.floor(Math.sqrt(r * r - j * j))
        for (let i = -w; i <= w; i++) {
          this.data[4 * ((cz + j) * texSize + cx + i) + 1] = Math.round(
            255 * clamp(1.66 - (i * i + j * j) / (r * r))
          )
        }
      }
    }
    this.tex.clearUpdateRanges()
    this.tex.needsUpdate = true
  }
  stamp(p: Point, yaw: number, width: number) {
    if (bridge(p.x, p.z)) return
    const x = (p.x + size * 0.5) * scale,
      z = (p.z + size * 0.5) * scale
    const cx = Math.round(x),
      cz = Math.round(z),
      cos = Math.cos(yaw),
      sin = Math.sin(yaw)
    const side = width * 0.09 * scale
    for (let j = cz - 3; j <= cz + 3; j++) {
      const at = (j * texSize + cx) * 4
      for (let i = -3; i <= 3; i++) {
        const dx = cx + i - x,
          dz = j - z
        const cross = dx * cos + dz * sin,
          forward = dz * cos - dx * sin
        if (Math.abs(cross) > side + 0.29 || Math.abs(forward + 0.19 * Math.abs(cross)) > 1.18) continue
        const v = Math.abs(forward) < 0.65 ? 185 : 94
        this.data[at + i * 4] = Math.min(246, this.data[at + i * 4] * 0.4 + v)
      }
      this.tex.addUpdateRange(at - 12, 28)
    }
    this.tex.needsUpdate = true
  }
  mark(p: Unit) {
    const prev = this.last.get(p)
    let left = prev ? dist(p, prev) : Infinity
    if (!prev || left > 5) {
      this.last.set(p, { x: p.x, z: p.z })
      return
    }
    const w = specs[p.model].width
    while (left >= 0.267) {
      const q = offset(prev, angle(prev, p), 0.267)
      for (const d of [-1, 1]) this.stamp(offset(q, p.yaw + d * Math.PI * 0.5, w * 0.413), p.yaw, w)
      Object.assign(prev, q)
      left -= 0.267
    }
  }
}
const waterGLSL = `
uniform sampler2D field;
uniform float season;
uniform float seconds;
uniform vec2 playerXZ;
// Project the reflected direction through the canopy, with two heights for depth.
vec3 reflection(vec3 surface, float flow) {
  vec3 ray=normalize(surface-cameraPosition);
  vec2 dir=ray.xz/max(.25,-ray.y);
  vec2 wave=vec2(sin(dot(surface.xz, vec2(2.4,8.1))+seconds*(.84+flow)),
    cos(dot(surface.xz,vec2(1.4,6.7))-seconds*1.64));
  wave+=.47*sin(surface.zx*vec2(34.,48.)+surface.xz*6.+seconds*2.97);
  dir+=wave*(.008+.057*flow)*(1.-season*.74);
  float tree=texture2D(field,(surface.xz+dir*7.2)/176.+.5).g*.67+
             texture2D(field,(surface.xz+dir*4.4)/176.+.5).g*.33;
  vec3 sky=mix(vec3(.55,.66,.67),vec3(.72,.82,.96),season);
  vec3 c=mix(sky,vec3(.042,.082,.048),tree);
  float tank=1.-smoothstep(.72,1.64,length((playerXZ-surface.xz-dir*1.45)*vec2(1.,.7)));
  c=mix(c,vec3(.065,.079,.05),tank);
  float glint=pow(max(0.,dot(normalize(vec3(dir.x,1.,dir.y)),normalize(vec3(-23.,31.,-18.)))),170.);
  return c*(.73+wave.x*(.027+.081*flow))+vec3(1.,.84,.52)*glint*1.27;
}`

export class Ground {
  private field = new Field()
  private geo = new T.PlaneGeometry(size, size, segments, segments).rotateX(-Math.PI / 2)
  private base = new Float32Array((segments + 1) ** 2)
  private material = new T.MeshLambertMaterial()
  private count = 0
  private parameters = {
    season: { value: 0 },
    seconds: { value: 0 },
    field: { value: this.field.tex },
    playerXZ: { value: new T.Vector2() },
  }
  constructor(scene: T.Scene, game: Battle) {
    const g = this.geo
    const attr = g.attributes.position
    const data = new Float32Array(attr.count * 4)
    for (let i = 0; i < attr.count; i++) {
      const x = attr.getX(i),
        z = attr.getZ(i)
      attr.setY(i, (this.base[i] = height(x, z)))
      data[i * 4] = clamp(road(x, z) / 5.5)
      data[i * 4 + 1] = wetness(x, z)
      data[i * 4 + 2] = clamp((3.9 - bank(x, z)) * 0.54)
    }
    g.setAttribute('soil', new T.BufferAttribute(data, 4))
    const map = new T.TextureLoader().load(terrain)
    map.colorSpace = T.SRGBColorSpace
    map.anisotropy = 4
    this.material.map = map
    this.material.onBeforeCompile = (s) => {
      Object.assign(s.uniforms, this.parameters)
      const common = 'varying vec4 earth;varying vec3 world;\n'
      s.vertexShader =
        common +
        'attribute vec4 soil;\n' +
        s.vertexShader.replace(
          '#include <begin_vertex>',
          '#include <begin_vertex>\nearth=soil;world=position;'
        )
      s.fragmentShader =
        common +
        waterGLSL +
        '\n' +
        s.fragmentShader
          .replace(
            '#include <map_fragment>',
            `
        #include <map_fragment>
        float tread=texture2D(field,world.xz/176.+.5).r;
        vec3 dirt=diffuseColor.rgb;
        float grit=dot(dirt,vec3(.4,.5,.1));
        float rough=fract(dot(floor(world.xz*31.),vec2(.618, .239)));
        float edge=sin(world.x*6.+world.z*5.)*.063+sin(world.z*8.9-world.x*2.95)*.047+.071*(rough-.5);
        float wet=earth.g+edge+clamp(grit-.21,-.27,.2)*.38;
        float rut=smoothstep(.05,.36,grit)+earth.r*.52;
        float snow=season*clamp(.09+rut+edge*.51,.06,.97);
        vec3 powder=vec3(.56,.646,.72)*(.72+grit*.96+rough*.096);
        dirt=mix(dirt,dirt*vec3(.45,.44,.4),clamp(wet+earth.b,0.,1.));
        dirt=mix(dirt,powder,snow);
        dirt=mix(dirt,vec3(.079,.046,.025)+.23*dirt,earth.w*.98);
        dirt=mix(dirt,vec3(.032,.022,.012)+dirt*.18,tread*(.74+.18*season));
        diffuseColor.rgb=dirt;
      `
          )
          .replace(
            '#include <opaque_fragment>',
            `
        if(wet>.79 && earth.w<.25) {
          float film=smoothstep(.79,.988,wet)*(1.-.62*tread);
          outgoingLight=mix(outgoingLight,reflection(world,0.)*vec3(.83,.81,.71),film*(.256+.20*season));
        }
        #include <opaque_fragment>
      `
          )
    }
    // Share the continuous elevation/normal buffers, cull 22 m terrain tiles
    // individually. Deformed crater rims can cross a tile without a seam.
    const tile = segments / 8
    for (let j = 0; j < segments; j += tile)
      for (let i = 0; i < segments; i += tile) {
        const part = new T.BufferGeometry(),
          indices: number[] = []
        for (const [key, attribute] of Object.entries(g.attributes)) part.setAttribute(key, attribute)
        for (let row = j; row < j + tile; row++) {
          const start = (row * segments + i) * 6
          for (let k = start; k < start + tile * 6; k++) indices.push(g.index!.array[k])
        }
        part.setIndex(indices)
        part.boundingSphere = new T.Sphere(
          new T.Vector3((i + tile * 0.5) * 0.5 - size * 0.5, 1.6, (j + tile * 0.5) * 0.5 - size * 0.5),
          16.1
        )
        const ground = new T.Mesh(part, this.material)
        ground.receiveShadow = true
        scene.add(ground)
      }
    this.stream(scene)
    this.reset(game)
  }
  private stream(scene: T.Scene) {
    const g = new T.PlaneGeometry(size, 6, segments, 1).rotateX(-Math.PI / 2)
    const v = g.attributes.position
    for (let i = 0; i < v.count; i++) v.setXYZ(i, v.getX(i), -0.115, creek(v.getX(i)) + v.getZ(i))
    const mat = new T.MeshLambertMaterial({ color: 0x485b47, side: T.DoubleSide })
    mat.onBeforeCompile = (s) => {
      Object.assign(s.uniforms, this.parameters)
      s.vertexShader =
        'varying vec3 surface;\n' +
        s.vertexShader.replace('#include <begin_vertex>', '#include <begin_vertex>\nsurface=position;')
      s.fragmentShader =
        'varying vec3 surface;\n' +
        waterGLSL +
        '\n' +
        s.fragmentShader.replace(
          '#include <opaque_fragment>',
          `
       outgoingLight=mix(outgoingLight,reflection(surface,1.)*vec3(.64,.89,1.),.39+.18*season);
       float eddy=sin(surface.x*2.1+surface.z*1.5-seconds*.88);
       float foam=sin(eddy+surface.z*11.-seconds*1.7)+sin(surface.z*16.+surface.x*3.35-seconds*2.4);
       float attenuation=1.-smoothstep(.24,1.,fwidth(foam));
       outgoingLight+=vec3(.13,.16,.15)*smoothstep(1.6,2.,foam)*attenuation;
       #include <opaque_fragment>
      `
        )
    }
    const mesh = new T.Mesh(g, mat)
    mesh.receiveShadow = true
    scene.add(mesh)
  }
  private crater(c: Crater) {
    const a = this.geo.attributes.position,
      s = this.geo.attributes.soil
    const cx = Math.round((c.x + size / 2) * 2),
      cz = Math.round((c.z + size / 2) * 2)
    for (let i = cx - 6; i <= cx + 6; i++)
      for (let j = cz - 6; j <= cz + 6; j++) {
        if (i < 0 || j < 0 || i > segments || j > segments) continue
        const idx = j * (segments + 1) + i,
          x = a.getX(idx),
          z = a.getZ(idx)
        const r = Math.hypot(x - c.x, z - c.z) / c.radius + 0.053 * Math.sin(x * 23 + z * 9)
        if (r >= 1.32 || bridge(x, z)) continue
        const lip = Math.exp(-(((r - 0.84) * 6) ** 2))
        const y = this.base[idx] + c.radius * (0.082 * lip - 0.205 * clamp(1 - r * r * 1.72))
        a.setY(idx, s.getW(idx) > 0.45 ? Math.min(a.getY(idx), y) : y)
        s.setW(idx, Math.max(s.getW(idx), clamp(1.78 - r * 1.49)))
      }
    a.needsUpdate = s.needsUpdate = true
    this.geo.computeVertexNormals()
  }
  reset(g: Battle) {
    const a = this.geo.attributes.position,
      s = this.geo.attributes.soil
    for (let i = 0; i < a.count; i++) {
      a.setY(i, this.base[i])
      s.setW(i, 0)
    }
    a.needsUpdate = s.needsUpdate = true
    this.geo.computeVertexNormals()
    this.count = 0
    this.field.reset(g)
  }
  update(g: Battle, dt: number) {
    this.parameters.season.value = Number(g.winter)
    this.parameters.seconds.value += dt
    this.parameters.playerXZ.value.set(g.focus.x, g.focus.z)
    while (this.count < g.craters.length) this.crater(g.craters[this.count++])
    for (const p of g.players) if (p.hp) this.field.mark(p)
    for (const u of g.enemies) if (u.spotted && u.hp > 0 && u.model !== 'squad') this.field.mark(u)
  }
}
