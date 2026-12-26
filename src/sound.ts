import gun from '../assets/gun.wav'
import impact from '../assets/impact.wav'
import bank from '../assets/soundbank.wav'
import { cues } from './cues.ts'
import { clamp, delta, dist, specs, type Model, type Point } from './data.ts'
import type { Battle, Effect } from './sim.ts'

type Clip = keyof typeof cues | 'gun' | 'impact'
type Channel = { id: Clip; source: AudioBufferSourceNode; volume: GainNode; pan: StereoPannerNode }
const motorFor = (m: Model): Clip =>
  m === 'stuart' || m === 'luchs' ? 'light' : m === 'jumbo' || m === 'tiger' ? 'heavy' : 'medium'

export class Sound {
  enabled = true
  private ctx?: AudioContext
  private mix?: DynamicsCompressorNode
  private cabin?: BiquadFilterNode
  private buffers = new Map<Clip, AudioBuffer>()
  private beds = new Map<string, Channel>()
  private active = new Set<AudioBufferSourceNode>()
  private paused = false
  private waiting: Effect[] = []
  private listener: Point = { x: 0, z: 43 }
  private yaw = 0
  private lastGun = 0
  private nextBoom = 9
  private talking = 0
  private model: Model = 'sherman'
  private current?: Battle

  async start() {
    if (!this.enabled) return
    if (this.ctx) {
      if (this.ctx.state === 'suspended' && !this.paused) await this.ctx.resume()
      return
    }
    const ctx = (this.ctx = new AudioContext())
    this.mix = ctx.createDynamicsCompressor()
    this.mix.threshold.value = -9
    this.mix.ratio.value = 5
    this.cabin = ctx.createBiquadFilter()
    this.cabin.type = 'lowpass'
    this.cabin.Q.value = -3
    this.cabin.frequency.value = 20000
    this.mix.connect(this.cabin).connect(ctx.destination)
    const [cannon, hit, all] = await Promise.all(
      [gun, impact, bank].map(async (url) => ctx.decodeAudioData(await (await fetch(url)).arrayBuffer()))
    )
    this.buffers.set('gun', cannon)
    this.buffers.set('impact', hit)
    for (const [id, [offset, length]] of Object.entries(cues)) {
      // Copy exact clip boundaries once. Pitch changes can never spill into a neighbouring call.
      const clip = ctx.createBuffer(1, Math.round(length * all.sampleRate), all.sampleRate)
      all.copyFromChannel(clip.getChannelData(0), 0, Math.round(offset * all.sampleRate))
      this.buffers.set(id as Clip, clip)
    }
    for (const e of this.waiting.splice(0)) this.play(e)
  }
  reset() {
    this.talking = 0
    this.waiting.length = 0
    for (const source of this.active) source.stop()
    this.active.clear()
  }
  mute() {
    this.enabled = !this.enabled
    if (this.enabled) void this.start()
    this.pause(this.paused)
  }
  pause(flag: boolean) {
    this.paused = flag
    if (this.ctx) {
      if (!this.enabled || flag) void this.ctx.suspend()
      else void this.ctx.resume()
    }
  }
  private channel(id: Clip, gain: number, speed = 1, pan = 0, delay = 0, loop = false) {
    const ctx = this.ctx!,
      source = ctx.createBufferSource(),
      volume = ctx.createGain(),
      panner = ctx.createStereoPanner()
    source.buffer = this.buffers.get(id)!
    source.playbackRate.value = speed
    source.loop = loop
    volume.gain.value = gain
    panner.pan.value = pan
    source.connect(volume).connect(panner).connect(this.mix!)
    if (!loop) {
      this.active.add(source)
      source.onended = () => this.active.delete(source)
    }
    source.start(ctx.currentTime + delay)
    return { source, volume, pan: panner, id }
  }
  private bed(track: string, id: Clip, gain: number, speed = 1, pan = 0) {
    const t = this.ctx!.currentTime
    let c = this.beds.get(track)
    if (!c || c.id !== id) {
      if (c) {
        c.volume.gain.setTargetAtTime(0, t, 0.06)
        c.source.stop(t + 0.35)
      }
      c = this.channel(id, 0, speed, pan, 0, true)
      this.beds.set(track, c)
    }
    c.volume.gain.setTargetAtTime(gain, t, 0.091)
    c.source.playbackRate.setTargetAtTime(speed, t, 0.13)
    c.pan.pan.setTargetAtTime(pan, t, 0.12)
  }
  private pan(p: Point) {
    return clamp(
      ((p.x - this.listener.x) * Math.cos(this.yaw) - (p.z - this.listener.z) * Math.sin(this.yaw)) / 16,
      -0.87,
      0.87
    )
  }
  update(g: Battle, yaw: number, dt: number, enclosed = false) {
    const p = g.player
    this.listener = p
    this.yaw = yaw
    this.model = p.model
    if (!this.ctx || !this.buffers.size || this.paused || !this.enabled) return
    const now = this.ctx.currentTime
    const cut = enclosed ? 2200 : 20000
    if (this.cabin && Math.abs(this.cabin.frequency.value - cut) > 10)
      this.cabin.frequency.setTargetAtTime(cut, now, 0.08)
    const v = clamp(Math.abs(p.speed) / specs[p.model].speed)
    const angle = p.gun - p.yaw
    if (this.current !== g) {
      this.lastGun = angle
      this.nextBoom = now + 7
      this.current = g
    }
    const servo = clamp((Math.abs(delta(this.lastGun, angle)) / Math.max(0.001, dt)) * 0.88)
    this.lastGun = angle
    const live = p.hp > 0 ? (now < this.talking ? 0.5 : 1) : 0
    this.bed(
      'engine',
      motorFor(p.model),
      live * (0.072 + v * 0.109),
      (0.8 + v * 0.57) * (p.faults.engine ? 0.75 : 1)
    )
    this.bed('chain', 'tracks', live * v * 0.132, 0.61 + v * 0.82)
    this.bed('motor', 'servo', live * 0.054 * servo, 0.9 + 0.14 * servo)
    this.bed('ambience', g.winter ? 'wind' : 'birds', g.winter ? 0.11 : 0.079, g.winter ? 0.94 : 1)
    // The nearest engine is audible beyond visual range, also through foliage.
    let closest = 48,
      model: Model = 'panzer',
      pan = 0,
      speed = 0
    for (const u of [...g.enemies, ...g.players]) {
      if (u === p) continue
      const d = dist(u, p)
      if (u.hp && u.model !== 'squad' && u.model !== 'pak' && d < closest) {
        closest = d
        model = u.model
        pan = this.pan(u)
        speed = Math.abs(u.speed)
      }
    }
    this.bed(
      'distantTank',
      motorFor(model),
      (0.055 + 0.026 * speed) * (1 - closest / 48),
      0.7 + speed * 0.19,
      pan
    )
    if (now > this.nextBoom) {
      this.channel('distant', 0.123, 0.83 + Math.random() * 0.25, Math.random() * 1.5 - 0.75)
      this.nextBoom = now + 14 + Math.random() * 20
    }
  }
  play(e: Effect) {
    if (!this.ctx || !this.enabled || this.paused) return
    if (!this.buffers.size) {
      if (this.waiting.length < 12) this.waiting.push(e)
      return
    }
    const now = this.ctx.currentTime,
      pan = this.pan(e),
      d = dist(this.listener, e)
    const amp = clamp(1.2 - d / 51, 0.12, 1)
    const speak = (id: Clip, delay = 0.15) => {
      if (now < this.talking) return
      this.talking = now + 1.92 + delay
      this.channel(id, 0.49, 1, 0, delay)
    }
    switch (e.type) {
      case 'crew':
        if (e.call) speak(e.call)
        break
      case 'fire': {
        const speed = e.enemy ? 0.87 : this.model === 'stuart' ? 1.29 : this.model === 'jumbo' ? 0.91 : 0.98
        this.channel('gun', amp * (e.enemy ? 0.44 : 0.69), speed, pan)
        this.channel('gun', amp * 0.155, speed * 0.77, -0.38 - pan * 0.51, 0.39 + d / 240)
        this.channel('gun', amp * 0.077, speed * 0.68, 0.44, 0.73)
        if (!e.enemy && !e.remote) {
          this.channel('case', 0.17, 1.08, 0.31, 0.34)
          this.channel(
            'reload',
            0.25,
            this.model === 'stuart' ? 1.36 : 1,
            -0.22,
            Math.max(0.45, specs[this.model].reload - 0.84)
          )
        }
        break
      }
      case 'ricochet':
        this.channel('bounce', 0.34 * amp, 0.78 + Math.random() * 0.26, pan, 0.05)
        break
      case 'armor':
        this.channel('impact', 0.29 * amp, 1.32, pan)
        break
      case 'impact':
        this.channel('impact', 0.34 * amp, 0.94 + Math.random() * 0.15, pan)
        break
      case 'collapse':
      case 'fall':
        this.channel('wood', 0.38 * amp, e.type === 'fall' ? 1 : 0.83, pan)
        break
      case 'bail':
        speak('destroyed', 0.27)
        break
      case 'secondary':
      case 'kill':
      case 'blast':
        this.channel(
          'explosion',
          amp * (e.type === 'secondary' ? 0.35 : 0.58),
          e.type === 'blast' ? 1 : 0.85,
          pan
        )
        if (e.type === 'kill' && e.enemy) speak('destroyed', 0.63)
        break
    }
  }
}
