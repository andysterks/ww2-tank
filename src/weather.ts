import * as T from 'three'
import { height, randomizer, clamp, dist, type Point } from './data.ts'
import type { Battle } from './sim.ts'
import { matte } from './mesh.ts'
import { softSpot } from './effects.ts'

// Time and weather are uniforms so a season change never reloads the level.
export class Weather {
  canopy = matte.clone()
  grass = matte.clone()
  scenery = matte.clone()
  private uniforms = { windTime: { value: 0 }, winter: { value: 0 } }
  private group = new T.Group()
  private fog: T.Sprite[] = []
  private motes: T.Points<T.BufferGeometry, T.PointsMaterial>
  private shafts: T.Mesh[] = []
  private random = randomizer(282375)
  constructor(scene: T.Scene) {
    this.canopy.onBeforeCompile = (s) => {
      Object.assign(s.uniforms, this.uniforms)
      const common = 'uniform float windTime,winter; varying float cover, localY,snow;\n'
      s.vertexShader =
        common +
        'attribute float reveal;attribute float sway;\n' +
        s.vertexShader.replace(
          '#include <begin_vertex>',
          `
        #include <begin_vertex>
        cover=reveal; localY=position.y;
        float phase=windTime+dot(instanceMatrix[3].xz,vec2(.56,.35));
        float f=sin(phase*1.48+position.y*.22)+.64*sin(phase*.76+position.x*.71);
        transformed.x+=sway*.011*max(0.,position.y-.5)*f;
        transformed.z+=sway*.054*clamp(position.y*.41,0.,1.)*sin(phase*1.58+position.z);
        float surface=smoothstep(.12,.82,abs(normal.y));
        snow=clamp(surface*(.81+.17*sin(position.x*8.+position.z*3.)),0.,1.);
      `
        )
      s.fragmentShader =
        common +
        s.fragmentShader
          .replace(
            '#include <clipping_planes_fragment>',
            `
        #include <clipping_planes_fragment>
        float noise=fract(52.982*fract(dot(floor(gl_FragCoord.xy),vec2(.06711,.005838))));
        if(localY>1.07 && cover>noise) discard;
      `
          )
          .replace(
            '#include <color_fragment>',
            `
        #include <color_fragment>
        vec3 cold=mix(vec3(.038,.077,.076),diffuseColor.rgb,.48);
        cold=mix(cold,vec3(.61,.70,.77),snow);
        diffuseColor.rgb=mix(diffuseColor.rgb,cold,winter);
      `
          )
    }
    this.grass.onBeforeCompile = (s) => {
      Object.assign(s.uniforms, this.uniforms)
      s.vertexShader =
        'uniform float windTime;\n' +
        s.vertexShader.replace(
          '#include <begin_vertex>',
          `
        #include <begin_vertex>
        if(color.g>color.r*.91 && color.g>color.b*2. && gl_VertexID%3==2){
          float wind=sin(dot(position.xz,vec2(.83,.59))+windTime*2.27);
          transformed.x+=wind*.095;
          transformed.z+=wind*.041;
        }
      `
        )
      s.fragmentShader =
        'uniform float winter;\n' +
        s.fragmentShader.replace(
          '#include <color_fragment>',
          `
        #include <color_fragment>
        diffuseColor.rgb=mix(diffuseColor.rgb,vec3(.31,.355,.38)+diffuseColor.rgb*.53,winter);
      `
        )
    }
    this.scenery.onBeforeCompile = (s) => {
      Object.assign(s.uniforms, this.uniforms)
      s.vertexShader =
        'varying float frost;\n' +
        s.vertexShader.replace(
          '#include <begin_vertex>',
          '#include <begin_vertex>\nfrost=max(0.,normal.y);'
        )
      s.fragmentShader =
        'uniform float winter;varying float frost;\n' +
        s.fragmentShader.replace(
          '#include <color_fragment>',
          '#include <color_fragment>\ndiffuseColor.rgb=mix(diffuseColor.rgb,vec3(.59,.67,.71),winter*frost*.75);'
        )
    }
    scene.add(this.group)
    const rnd = this.random
    const mist = new T.SpriteMaterial({
      map: softSpot,
      color: 0xdbe4cc,
      depthWrite: false,
      transparent: true,
      opacity: 0.095,
    })
    for (let i = 0; i < 18; i++) {
      const sprite = new T.Sprite(mist.clone())
      sprite.scale.set(14 + rnd() * 16, 3.6 + rnd() * 3.7, 1)
      this.group.add(sprite)
      this.fog.push(sprite)
    }
    const shaft = new T.ShaderMaterial({
      transparent: true,
      depthWrite: false,
      side: T.DoubleSide,
      blending: T.AdditiveBlending,
      uniforms: this.uniforms,
      vertexShader: `varying vec2 v; uniform float windTime;
        void main(){
          v=uv;
          vec3 base=(modelMatrix*vec4(0.,0.,0.,1.)).xyz;
          vec3 side=normalize(cross(vec3(-.74,1.,-.58),cameraPosition-base));
          float radius=length(modelMatrix[0].xyz);
          vec3 p=base+uv.y*vec3(-11.5,15.5,-9.);
          p+=side*((uv.x-.5)*radius*(1.42-uv.y*.67)+.16*sin(windTime*.57+base.x));
          gl_Position=projectionMatrix*viewMatrix*vec4(p,1.);
        }`,
      fragmentShader: `varying vec2 v;uniform float windTime,winter;
        void main(){
          float d=abs(v.x-.5)*2.;
          float a=pow(1.-d,2.)*(1.-v.y)*smoothstep(0.,.26,v.y);
          float lines=.56+.31*cos(v.x*32.+windTime*.31)+.13*sin(v.x*75.);
          gl_FragColor=vec4(mix(vec3(1.,.88,.49),vec3(.72,.87,1.),winter),a*.143*lines);
        }`,
    })
    const beams = new T.PlaneGeometry()
    for (let i = 0; i < 12; i++) {
      const light = new T.Mesh(beams, shaft)
      light.scale.setScalar(2.6 + rnd() * 6.5)
      light.frustumCulled = false
      this.shafts.push(light)
      this.group.add(light)
    }
    const g = new T.BufferGeometry()
    const vertices = new Float32Array(1050 * 3)
    for (let i = 0; i < vertices.length; i++) vertices[i] = rnd()
    g.setAttribute('position', new T.Float32BufferAttribute(vertices, 3))
    const m = new T.PointsMaterial({
      color: 0xffeca4,
      size: 0.071,
      map: softSpot,
      transparent: true,
      opacity: 0.71,
      depthWrite: false,
    })
    m.onBeforeCompile = (s) => {
      Object.assign(s.uniforms, this.uniforms)
      s.vertexShader =
        'uniform float windTime,winter;\n' +
        s.vertexShader.replace(
          '#include <begin_vertex>',
          `
        #include <begin_vertex>
        vec3 drift=vec3(.69+.35*sin(position.y*30.),mix(-.084,-1.77,winter),.19);
        vec3 span=vec3(46.,17.,46.);
        transformed=mod(position*span+windTime*drift+modelMatrix[3].xyz*-1.,span)-vec3(23.,1.,23.);
        transformed.x+=.57*sin(windTime+position.z*47.);
      `
        )
    }
    this.motes = new T.Points(g, m)
    this.motes.frustumCulled = false
    this.group.add(this.motes)
  }
  private place(o: T.Object3D, p: Point, x: number, z: number, span: number, y: number) {
    const dx = x + span * Math.round((p.x - x) / span),
      dz = z + span * Math.round((p.z - z) / span)
    o.position.set(dx, height(dx, dz) + y, dz)
  }
  update(g: Battle, dt: number, detail: boolean) {
    const p = g.player,
      t = (this.uniforms.windTime.value += dt)
    this.uniforms.winter.value = Number(g.winter)
    this.motes.position.set(p.x, 0, p.z)
    this.motes.geometry.setDrawRange(0, (g.winter ? 1050 : 164) * (detail ? 1 : 0.5))
    this.motes.material.color.set(g.winter ? 0xf5ffff : 0xffe1a1)
    this.motes.material.size = g.winter ? 0.129 : 0.077
    this.fog.forEach((f, i) => {
      this.place(f, p, Math.sin(27.1 * i) * 37 + t * 0.27, Math.sin(11 * i) * 39, 74, 1.54)
      const d = dist(p, f.position)
      f.material.opacity = (g.winter ? 0.128 : 0.088) * clamp((d - 9) / 15) * clamp((39 - d) / 6)
      f.visible = f.material.opacity > 0.001 && (detail || i % 2 === 0)
    })
    this.shafts.forEach((o, i) => {
      this.place(o, p, Math.sin(i * 172.7) * 23 + 2.1, Math.cos(i * 19.98) * 23 + 17, 50, -0.5)
      o.visible = dist(p, o.position) < 25 && (detail || i % 3 === 0)
    })
  }
}
