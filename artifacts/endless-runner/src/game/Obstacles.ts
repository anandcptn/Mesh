import * as THREE from 'three';
import { LANES, COLORS, COIN_COLLECT_RADIUS, MAGNET_RADIUS } from './constants';

export type ObstacleType = 'barrier_low' | 'barrier_high' | 'bollard' | 'crate' | 'train_full' | 'train_side';
export type PickupType   = 'coin' | 'magnet' | 'shield' | 'multiplier' | 'boost';

export interface ObstacleObj {
  mesh: THREE.Group | THREE.Mesh;
  type: ObstacleType;
  z: number;
  lane: number;  // -1 = multi-lane
  jumpable: boolean;
  rollable: boolean;
  hw: number; hh: number; hd: number;
  y: number;
  alive: boolean;
  animT: number;
}

export interface PickupObj {
  mesh: THREE.Mesh | THREE.Group;
  type: PickupType;
  x: number; y: number; z: number;
  alive: boolean;
  animT: number;
  glowT: number;
}

const RAMP_DIST = 120; // seconds to reach full difficulty

export class ObstacleManager {
  scene: THREE.Scene;
  obstacles: ObstacleObj[] = [];
  pickups: PickupObj[] = [];

  private nextObsZ = -25;
  private nextCoinZ = -15;
  private spawnCount = 0;
  private _rng: () => number;
  private _seed = 7;

  constructor(scene: THREE.Scene) {
    this.scene = scene;
    this._rng = () => {
      this._seed = (this._seed * 16807) % 2147483647;
      return (this._seed - 1) / 2147483646;
    };
  }

  reset() {
    this.obstacles.forEach(o => this.scene.remove(o.mesh as THREE.Object3D));
    this.pickups.forEach(p => this.scene.remove(p.mesh as THREE.Object3D));
    this.obstacles = [];
    this.pickups   = [];
    this.nextObsZ  = -25;
    this.nextCoinZ = -15;
    this.spawnCount = 0;
    this._seed = 7;
  }

  update(dt: number, scrollZ: number, gameSpeed: number, difficulty: number) {
    const baseGap = Math.max(10, 20 - difficulty * 9);

    // Spawn obstacles
    while (this.nextObsZ > scrollZ - 90) {
      this.spawnGroup(this.nextObsZ, difficulty);
      if (this.spawnCount % 6 === 0) this.spawnPowerUp(this.nextObsZ - 8);
      this.nextObsZ -= baseGap;
      this.spawnCount++;
    }

    // Spawn coins
    while (this.nextCoinZ > scrollZ - 90) {
      this.spawnCoinPath(this.nextCoinZ, difficulty);
      this.nextCoinZ -= 18 + difficulty * 4;
    }

    // Update and cull
    const CULL = scrollZ + 12;
    for (const o of this.obstacles) {
      o.animT += dt;
      if (o.z > CULL) { this.scene.remove(o.mesh as THREE.Object3D); o.alive = false; }
    }
    for (const p of this.pickups) {
      p.animT += dt;
      p.glowT += dt * 3;
      // Float & spin
      if (p.alive) {
        const bob = Math.sin(p.animT * 3.5) * 0.15;
        (p.mesh as THREE.Object3D).position.y = p.y + bob;
        (p.mesh as THREE.Object3D).rotation.y = p.animT * 2.5;
      }
      if (p.z > CULL) { this.scene.remove(p.mesh as THREE.Object3D); p.alive = false; }
    }

    this.obstacles = this.obstacles.filter(o => o.alive);
    this.pickups   = this.pickups.filter(p => p.alive);
  }

  private spawnGroup(z: number, difficulty: number) {
    const pattern = Math.floor(this._rng() * 12);
    const L = LANES;

    switch (pattern) {
      case 0:
        this.addObs('bollard', Math.floor(this._rng() * 3), z);
        break;
      case 1: {
        const skip = Math.floor(this._rng() * 3);
        [0, 1, 2].filter(i => i !== skip).forEach(i => this.addObs('bollard', i, z));
        break;
      }
      case 2:
        this.addObs('barrier_low', Math.floor(this._rng() * 3), z);
        break;
      case 3:
        this.addObs('barrier_high', 1, z);
        break;
      case 4:
        this.addObs('crate', Math.floor(this._rng() * 3), z);
        break;
      case 5:
        this.addObs('barrier_low', 0, z);
        this.addObs('barrier_high', 1, z);
        this.addObs('barrier_low', 2, z);
        break;
      case 6:
        this.addObs('crate', 0, z);
        this.addObs('crate', 2, z);
        break;
      case 7:
        if (difficulty > 0.4) this.addObs('train_side', 0, z);
        else this.addObs('bollard', 0, z);
        break;
      case 8:
        if (difficulty > 0.4) this.addObs('train_side', 2, z);
        else this.addObs('bollard', 2, z);
        break;
      case 9:
        this.addObs('barrier_high', Math.floor(this._rng() * 3), z);
        this.addObs('bollard', Math.floor(this._rng() * 3), z - 8);
        break;
      case 10:
        if (difficulty > 0.7) this.addObs('train_full', 1, z);
        else this.addObs('barrier_high', 1, z);
        break;
      case 11:
        this.addObs('bollard', 1, z);
        this.addObs('crate', 0, z - 6);
        this.addObs('crate', 2, z - 6);
        break;
    }
  }

  private addObs(type: ObstacleType, lane: number, z: number) {
    const group = new THREE.Group();
    let hw = 0.5, hh = 0.5, hd = 0.4, y = 0;
    let jumpable = false, rollable = false;

    switch (type) {
      case 'bollard': {
        hw = 0.20; hh = 0.55; hd = 0.20; y = 0.55;
        jumpable = true;
        const mat = new THREE.MeshLambertMaterial({ color: 0xffcc00, emissive: new THREE.Color(0x443300) });
        const body = new THREE.Mesh(new THREE.CylinderGeometry(0.18, 0.22, 1.1, 8), mat);
        body.castShadow = true;
        group.add(body);
        const top = new THREE.Mesh(new THREE.SphereGeometry(0.22, 8, 5), mat);
        top.position.y = 0.55;
        group.add(top);
        // Reflective band
        const bandMat = new THREE.MeshLambertMaterial({ color: 0xffffff });
        const band = new THREE.Mesh(new THREE.TorusGeometry(0.20, 0.04, 6, 12), bandMat);
        band.rotation.x = Math.PI / 2;
        band.position.y = 0.2;
        group.add(band);
        break;
      }
      case 'barrier_low': {
        hw = 0.90; hh = 0.28; hd = 0.18; y = 0.28; jumpable = true;
        const mat = new THREE.MeshLambertMaterial({ color: 0xff3311, emissive: new THREE.Color(0x330800) });
        const bar = new THREE.Mesh(new THREE.BoxGeometry(1.8, 0.56, 0.36), mat);
        bar.castShadow = true;
        group.add(bar);
        break;
      }
      case 'barrier_high': {
        hw = 0.90; hh = 0.7; hd = 0.18; y = 0.7; rollable = false;
        const mat = new THREE.MeshLambertMaterial({ color: 0xff8800, emissive: new THREE.Color(0x331a00) });
        const bar = new THREE.Mesh(new THREE.BoxGeometry(1.8, 1.4, 0.36), mat);
        bar.castShadow = true;
        group.add(bar);
        // Warning stripes
        const stripeMat = new THREE.MeshLambertMaterial({ color: 0x333333 });
        [-0.5, 0, 0.5].forEach(sx => {
          const s = new THREE.Mesh(new THREE.BoxGeometry(0.15, 1.42, 0.38), stripeMat);
          s.position.x = sx;
          group.add(s);
        });
        break;
      }
      case 'crate': {
        hw = 0.55; hh = 0.55; hd = 0.55; y = 0.55; jumpable = true;
        const mat = new THREE.MeshLambertMaterial({ color: 0xaa7733 });
        const box = new THREE.Mesh(new THREE.BoxGeometry(1.1, 1.1, 1.1), mat);
        box.castShadow = true;
        group.add(box);
        // Wood plank lines
        const plankMat = new THREE.MeshLambertMaterial({ color: 0x664422 });
        [-0.42, 0, 0.42].forEach(py => {
          const plank = new THREE.Mesh(new THREE.BoxGeometry(1.12, 0.08, 1.12), plankMat);
          plank.position.y = py;
          group.add(plank);
        });
        break;
      }
      case 'train_side': {
        // Blocks left or right 2 lanes — spawn at edge lane only
        hw = 3.5; hh = 1.5; hd = 1.8; y = 1.5; jumpable = false; rollable = false;
        const mat = new THREE.MeshLambertMaterial({ color: 0x1144cc, emissive: new THREE.Color(0x001133) });
        const body = new THREE.Mesh(new THREE.BoxGeometry(7, 3, 3.6), mat);
        body.castShadow = true;
        group.add(body);
        // Windshield
        const winMat = new THREE.MeshLambertMaterial({ color: 0x88aaff, emissive: new THREE.Color(0x112244) });
        const win = new THREE.Mesh(new THREE.BoxGeometry(6, 1.2, 0.1), winMat);
        win.position.set(0, 0.6, 1.85);
        group.add(win);
        // Wheels
        const wMat = new THREE.MeshLambertMaterial({ color: 0x222222 });
        [-2.5, 0, 2.5].forEach(wx => {
          const wheel = new THREE.Mesh(new THREE.CylinderGeometry(0.5, 0.5, 0.4, 10), wMat);
          wheel.rotation.z = Math.PI / 2;
          wheel.position.set(wx, -1.4, 0);
          group.add(wheel);
        });
        break;
      }
      case 'train_full': {
        hw = 4.5; hh = 1.5; hd = 1.8; y = 1.5;
        const mat = new THREE.MeshLambertMaterial({ color: 0x221166, emissive: new THREE.Color(0x110033) });
        const body = new THREE.Mesh(new THREE.BoxGeometry(9, 3, 3.6), mat);
        body.castShadow = true;
        group.add(body);
        break;
      }
    }

    const x = LANES[lane];
    group.position.set(x, y, z);

    this.scene.add(group);
    this.obstacles.push({ mesh: group, type, z, lane, jumpable, rollable, hw, hh, hd, y, alive: true, animT: 0 });
  }

  private spawnCoinPath(z: number, difficulty: number) {
    const pattern = Math.floor(this._rng() * 6);
    const count   = 6 + Math.floor(difficulty * 6);

    switch (pattern) {
      case 0: { // straight line
        const lane = Math.floor(this._rng() * 3);
        for (let i = 0; i < count; i++) {
          this.addPickup('coin', LANES[lane], 0.55, z - i * 2.5);
        }
        break;
      }
      case 1: { // zigzag
        for (let i = 0; i < count; i++) {
          const lane = i % 2 === 0 ? 0 : 2;
          this.addPickup('coin', LANES[lane], 0.55, z - i * 3);
        }
        break;
      }
      case 2: { // arc over all lanes
        for (let i = 0; i < count; i++) {
          const t = i / (count - 1);
          const x = -3 + t * 6;
          const y = 0.55 + Math.sin(t * Math.PI) * 2;
          this.addPickup('coin', x, y, z - i * 2);
        }
        break;
      }
      case 3: { // all 3 lanes parallel
        for (let i = 0; i < 4; i++) {
          for (let lane = 0; lane < 3; lane++) {
            this.addPickup('coin', LANES[lane], 0.55, z - i * 3);
          }
        }
        break;
      }
      case 4: { // jump arc
        for (let i = 0; i < 8; i++) {
          const t = i / 7;
          this.addPickup('coin', 0, 0.5 + Math.sin(t * Math.PI) * 3, z - i * 2.5);
        }
        break;
      }
      case 5: { // spiral
        for (let i = 0; i < count; i++) {
          const angle = (i / count) * Math.PI * 2;
          this.addPickup('coin', Math.cos(angle) * 2.5, 0.55 + Math.sin(angle) * 0.8, z - i * 2);
        }
        break;
      }
    }
  }

  private spawnPowerUp(z: number) {
    const types: PickupType[] = ['magnet', 'shield', 'multiplier', 'boost'];
    const t = types[Math.floor(this._rng() * 4)];
    const lane = Math.floor(this._rng() * 3);
    this.addPickup(t, LANES[lane], 1.0, z);
  }

  private addPickup(type: PickupType, x: number, y: number, z: number) {
    let mesh: THREE.Mesh;
    const colors: Record<PickupType, number> = {
      coin: COLORS.coin,
      magnet: COLORS.powerup_magnet,
      shield: COLORS.powerup_shield,
      multiplier: COLORS.powerup_multiplier,
      boost: COLORS.powerup_boost,
    };
    const c = colors[type];
    const emissive = new THREE.Color(c).multiplyScalar(0.4);
    const mat = new THREE.MeshLambertMaterial({ color: c, emissive });

    if (type === 'coin') {
      mesh = new THREE.Mesh(new THREE.CylinderGeometry(0.28, 0.28, 0.1, 12), mat);
      mesh.rotation.x = Math.PI / 2;
    } else {
      mesh = new THREE.Mesh(new THREE.SphereGeometry(0.38, 10, 8), mat);
      // Inner glow ring
      const ringMat = new THREE.MeshLambertMaterial({ color: 0xffffff, emissive: new THREE.Color(c).multiplyScalar(0.8) });
      const ring = new THREE.Mesh(new THREE.TorusGeometry(0.42, 0.06, 6, 16), ringMat);
      ring.rotation.x = Math.PI / 2;
      mesh.add(ring);
    }

    mesh.castShadow = true;
    mesh.position.set(x, y, z);
    this.scene.add(mesh);
    this.pickups.push({ mesh, type, x, y, z, alive: true, animT: 0, glowT: 0 });
  }

  checkObstacleHit(px: number, py: number, hw: number, hh: number, hd: number, rolling: boolean): boolean {
    for (const o of this.obstacles) {
      if (!o.alive) continue;
      const dx = Math.abs(px - LANES[o.lane]);
      const dz = Math.abs(0 - o.z);
      const dy = Math.abs(py - o.y);
      if (dx < hw + o.hw && dz < hd + o.hd && dy < hh + o.hh) {
        if (rolling && o.rollable) continue;
        if (o.jumpable && py > o.hh * 1.5) continue;
        return true;
      }
    }
    return false;
  }

  collectCoins(px: number, py: number, pz: number, radius: number): PickupObj[] {
    const collected: PickupObj[] = [];
    for (const p of this.pickups) {
      if (!p.alive || p.type !== 'coin') continue;
      const dx = px - p.x, dy = py - p.y, dz = pz - p.z;
      const dist = Math.sqrt(dx * dx + dy * dy + dz * dz);
      if (dist < radius + COIN_COLLECT_RADIUS) {
        p.alive = false;
        this.scene.remove(p.mesh as THREE.Object3D);
        collected.push(p);
      }
    }
    return collected;
  }

  collectPowerUp(px: number, py: number, pz: number): PickupObj | null {
    for (const p of this.pickups) {
      if (!p.alive || p.type === 'coin') continue;
      const dx = px - p.x, dy = py - p.y, dz = pz - p.z;
      if (Math.sqrt(dx * dx + dy * dy + dz * dz) < 1.4) {
        p.alive = false;
        this.scene.remove(p.mesh as THREE.Object3D);
        return p;
      }
    }
    return null;
  }

  magnetPull(cx: number, cy: number, cz: number, speed: number, dt: number) {
    for (const p of this.pickups) {
      if (!p.alive || p.type !== 'coin') continue;
      const m = p.mesh as THREE.Object3D;
      const dx = cx - m.position.x;
      const dy = cy - m.position.y;
      const dz = cz - m.position.z;
      const d  = Math.sqrt(dx * dx + dy * dy + dz * dz);
      if (d < MAGNET_RADIUS) {
        const pull = (1 - d / MAGNET_RADIUS) * speed;
        m.position.x += (dx / d) * pull * dt;
        m.position.y += (dy / d) * pull * dt;
        m.position.z += (dz / d) * pull * dt;
        p.x = m.position.x;
        p.y = m.position.y;
        p.z = m.position.z;
      }
    }
  }
}
