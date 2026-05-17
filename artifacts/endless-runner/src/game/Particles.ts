import * as THREE from 'three';

interface Particle {
  pos: THREE.Vector3;
  vel: THREE.Vector3;
  life: number;
  maxLife: number;
  size: number;
  startSize: number;
  endSize: number;
  color: THREE.Color;
  endColor: THREE.Color;
  gravity: number;
}

export class ParticleSystem {
  private scene: THREE.Scene;
  private particles: Particle[] = [];
  private points!: THREE.Points;
  private posArr!: Float32Array;
  private colArr!: Float32Array;
  private szArr!:  Float32Array;
  private readonly MAX = 2000;

  constructor(scene: THREE.Scene) {
    this.scene = scene;
    this.initGPU();
  }

  private initGPU() {
    const geo = new THREE.BufferGeometry();
    this.posArr = new Float32Array(this.MAX * 3);
    this.colArr = new Float32Array(this.MAX * 4);
    this.szArr  = new Float32Array(this.MAX);

    geo.setAttribute('position', new THREE.BufferAttribute(this.posArr, 3));
    geo.setAttribute('color',    new THREE.BufferAttribute(this.colArr, 4));
    geo.setAttribute('size',     new THREE.BufferAttribute(this.szArr,  1));

    const mat = new THREE.PointsMaterial({
      size: 0.3, vertexColors: true, transparent: true,
      depthWrite: false, blending: THREE.AdditiveBlending, sizeAttenuation: true,
    });
    this.points = new THREE.Points(geo, mat);
    this.points.frustumCulled = false;
    this.scene.add(this.points);
  }

  reset() { this.particles = []; }

  update(dt: number) {
    this.particles = this.particles.filter(p => {
      p.life -= dt;
      p.vel.y += p.gravity * dt;
      p.vel.multiplyScalar(Math.pow(0.92, dt * 60));
      p.pos.addScaledVector(p.vel, dt);
      return p.life > 0;
    });

    const count = Math.min(this.particles.length, this.MAX);
    for (let i = 0; i < count; i++) {
      const p = this.particles[i];
      const t = 1 - p.life / p.maxLife;
      const i3 = i * 3, i4 = i * 4;

      this.posArr[i3]     = p.pos.x;
      this.posArr[i3 + 1] = p.pos.y;
      this.posArr[i3 + 2] = p.pos.z;

      const col = p.color.clone().lerp(p.endColor, t);
      this.colArr[i4]     = col.r;
      this.colArr[i4 + 1] = col.g;
      this.colArr[i4 + 2] = col.b;
      this.colArr[i4 + 3] = 1 - t;

      this.szArr[i] = p.startSize + (p.endSize - p.startSize) * t;
    }
    // Zero out unused slots
    for (let i = count; i < Math.min(count + 10, this.MAX); i++) {
      const i4 = i * 4; this.colArr[i4 + 3] = 0;
    }

    const geo = this.points.geometry;
    (geo.getAttribute('position') as THREE.BufferAttribute).needsUpdate = true;
    (geo.getAttribute('color')    as THREE.BufferAttribute).needsUpdate = true;
    (geo.getAttribute('size')     as THREE.BufferAttribute).needsUpdate = true;
    geo.setDrawRange(0, count);
  }

  private spawn(count: number, pos: THREE.Vector3, cfg: {
    vel?: THREE.Vector3, velRand?: THREE.Vector3,
    life?: [number, number], size?: [number, number],
    color?: THREE.Color, endColor?: THREE.Color, gravity?: number,
  }) {
    const { vel = new THREE.Vector3(), velRand = new THREE.Vector3(1,1,1),
            life = [0.5, 1.2], size = [0.3, 0],
            color = new THREE.Color(1,1,1), endColor = new THREE.Color(0,0,0),
            gravity = -3 } = cfg;
    for (let i = 0; i < count; i++) {
      if (this.particles.length >= this.MAX) break;
      const maxL = life[0] + Math.random() * (life[1] - life[0]);
      this.particles.push({
        pos: pos.clone().addScaledVector(new THREE.Vector3(Math.random()-0.5, Math.random()-0.5, Math.random()-0.5), 0.2),
        vel: vel.clone().add(new THREE.Vector3(
          (Math.random()-0.5)*velRand.x,
          (Math.random()-0.5)*velRand.y,
          (Math.random()-0.5)*velRand.z,
        )),
        life: maxL, maxLife: maxL,
        size: size[0], startSize: size[0], endSize: size[1],
        color: color.clone(), endColor: endColor.clone(), gravity,
      });
    }
  }

  coinCollect(pos: THREE.Vector3) {
    this.spawn(12, pos, {
      vel: new THREE.Vector3(0, 3, 0), velRand: new THREE.Vector3(3, 2, 2),
      life: [0.3, 0.7], size: [0.25, 0],
      color: new THREE.Color(1, 0.9, 0.1), endColor: new THREE.Color(1, 0.5, 0),
      gravity: -8,
    });
  }

  dustCloud(pos: THREE.Vector3) {
    this.spawn(8, pos, {
      vel: new THREE.Vector3(0, 0.5, 1.5), velRand: new THREE.Vector3(1.5, 0.5, 1),
      life: [0.3, 0.6], size: [0.4, 0.8],
      color: new THREE.Color(0.7, 0.65, 0.55), endColor: new THREE.Color(0.7, 0.65, 0.55),
      gravity: 0.5,
    });
  }

  explosion(pos: THREE.Vector3) {
    this.spawn(30, pos, {
      vel: new THREE.Vector3(0, 2, 0), velRand: new THREE.Vector3(6, 5, 5),
      life: [0.3, 0.8], size: [0.5, 0],
      color: new THREE.Color(1, 0.6, 0.1), endColor: new THREE.Color(0.8, 0.1, 0),
      gravity: -4,
    });
  }

  sparks(pos: THREE.Vector3, dir: THREE.Vector3) {
    this.spawn(15, pos, {
      vel: dir.clone().multiplyScalar(4), velRand: new THREE.Vector3(4, 4, 4),
      life: [0.2, 0.5], size: [0.15, 0],
      color: new THREE.Color(1, 0.9, 0.3), endColor: new THREE.Color(1, 0.2, 0),
      gravity: -10,
    });
  }

  powerUpGlow(pos: THREE.Vector3, color: THREE.Color) {
    this.spawn(10, pos, {
      vel: new THREE.Vector3(0, 1.5, 0), velRand: new THREE.Vector3(1, 1, 1),
      life: [0.5, 1.0], size: [0.35, 0],
      color, endColor: new THREE.Color(0, 0, 0), gravity: 0.5,
    });
  }

  speedLines(pos: THREE.Vector3) {
    this.spawn(8, pos, {
      vel: new THREE.Vector3(0, 0, 6), velRand: new THREE.Vector3(3, 2, 3),
      life: [0.1, 0.3], size: [0.12, 0],
      color: new THREE.Color(0.7, 0.9, 1), endColor: new THREE.Color(0, 0, 0),
      gravity: 0,
    });
  }

  confetti(pos: THREE.Vector3) {
    for (let i = 0; i < 20; i++) {
      const hue = Math.random() * 360;
      const c = new THREE.Color().setHSL(hue / 360, 0.9, 0.6);
      this.spawn(1, pos, {
        vel: new THREE.Vector3((Math.random()-0.5)*4, 3+Math.random()*3, (Math.random()-0.5)*3),
        velRand: new THREE.Vector3(0, 0, 0),
        life: [1.0, 2.0], size: [0.2, 0.05],
        color: c, endColor: c, gravity: -5,
      });
    }
  }

  trail(pos: THREE.Vector3, color: THREE.Color) {
    this.spawn(3, pos, {
      vel: new THREE.Vector3(0, 0, 1), velRand: new THREE.Vector3(0.5, 0.5, 0.5),
      life: [0.15, 0.4], size: [0.2, 0],
      color, endColor: new THREE.Color(0, 0, 0), gravity: 0,
    });
  }
}
