import * as THREE from 'three';
import { LANES, GROUND_Y, JUMP_HEIGHT, JUMP_DURATION, ROLL_DURATION, LANE_SWITCH_SPEED, POWERUP_DURATION, COLORS } from './constants';

export type PlayerState = 'idle' | 'running' | 'jumping' | 'rolling' | 'stumble' | 'dead';

export interface PowerUps {
  magnetTimer: number;
  shieldTimer: number;
  multiplierTimer: number;
  boostTimer: number;
}

export class Player {
  group: THREE.Group;

  // Parts
  private torso!: THREE.Mesh;
  private head!: THREE.Mesh;
  private upperArmL!: THREE.Mesh; private lowerArmL!: THREE.Mesh;
  private upperArmR!: THREE.Mesh; private lowerArmR!: THREE.Mesh;
  private upperLegL!: THREE.Mesh; private lowerLegL!: THREE.Mesh;
  private upperLegR!: THREE.Mesh; private lowerLegR!: THREE.Mesh;
  private shieldMesh!: THREE.Mesh;
  private backpack!: THREE.Mesh;

  state: PlayerState = 'idle';
  laneIndex = 1;
  laneTarget = 1;
  posX = 0;
  posY = GROUND_Y;
  jumpT = 0;
  rollTimer = 0;
  stumbleTimer = 0;
  animTime = 0;
  leanAngle = 0;
  lives = 3;
  hitFlash = 0;
  invincibleTimer = 0;

  powerUps: PowerUps = { magnetTimer: 0, shieldTimer: 0, multiplierTimer: 0, boostTimer: 0 };

  readonly MAX_LIVES = 3;
  private skinMat!: THREE.MeshLambertMaterial;
  private bodyMat!: THREE.MeshLambertMaterial;
  private shoeMat!: THREE.MeshLambertMaterial;

  constructor() {
    this.group = new THREE.Group();
    this.group.position.set(LANES[1], GROUND_Y, 0);
    this.build();
  }

  private mat(color: number) {
    return new THREE.MeshLambertMaterial({ color });
  }

  private box(w: number, h: number, d: number, mat: THREE.Material) {
    return new THREE.Mesh(new THREE.BoxGeometry(w, h, d), mat);
  }

  private build() {
    this.skinMat = this.mat(COLORS.player_skin);
    this.bodyMat = this.mat(COLORS.player_body);
    this.shoeMat = this.mat(COLORS.player_shoe);
    const bagMat = this.mat(0x442211);
    const hairMat = this.mat(0x221100);
    const pantsColor = 0x112244;
    const pantsMat = this.mat(pantsColor);

    // Torso
    this.torso = this.box(0.52, 0.62, 0.28, this.bodyMat);
    this.torso.position.set(0, 0.95, 0);
    this.group.add(this.torso);

    // Head
    this.head = this.box(0.38, 0.38, 0.34, this.skinMat);
    this.head.position.set(0, 1.42, 0);
    this.group.add(this.head);

    // Hair
    const hair = this.box(0.40, 0.14, 0.36, hairMat);
    hair.position.set(0, 0.22, -0.02);
    this.head.add(hair);

    // Backpack
    this.backpack = this.box(0.30, 0.50, 0.18, bagMat);
    this.backpack.position.set(0, 0.95, 0.18);
    this.group.add(this.backpack);

    // Arms
    const armUpper = () => this.box(0.18, 0.32, 0.18, this.bodyMat);
    const armLower = () => this.box(0.16, 0.30, 0.16, this.skinMat);

    this.upperArmL = armUpper();
    this.upperArmL.position.set(-0.38, 1.06, 0);
    this.group.add(this.upperArmL);

    this.lowerArmL = armLower();
    this.lowerArmL.position.set(0, -0.3, 0);
    this.upperArmL.add(this.lowerArmL);

    this.upperArmR = armUpper();
    this.upperArmR.position.set(0.38, 1.06, 0);
    this.group.add(this.upperArmR);

    this.lowerArmR = armLower();
    this.lowerArmR.position.set(0, -0.3, 0);
    this.upperArmR.add(this.lowerArmR);

    // Legs
    const legUpper = () => this.box(0.22, 0.38, 0.22, pantsMat);
    const legLower = () => this.box(0.20, 0.36, 0.20, pantsMat);
    const foot = () => {
      const f = this.box(0.22, 0.14, 0.30, this.shoeMat);
      f.position.set(0, -0.10, 0.04);
      return f;
    };

    this.upperLegL = legUpper();
    this.upperLegL.position.set(-0.16, 0.60, 0);
    this.group.add(this.upperLegL);

    this.lowerLegL = legLower();
    this.lowerLegL.position.set(0, -0.37, 0);
    this.upperLegL.add(this.lowerLegL);
    this.lowerLegL.add(foot());

    this.upperLegR = legUpper();
    this.upperLegR.position.set(0.16, 0.60, 0);
    this.group.add(this.upperLegR);

    this.lowerLegR = legLower();
    this.lowerLegR.position.set(0, -0.37, 0);
    this.upperLegR.add(this.lowerLegR);
    this.lowerLegR.add(foot());

    // Shield mesh (invisible until active)
    const shieldGeo = new THREE.SphereGeometry(1.1, 12, 8);
    const shieldMat = new THREE.MeshLambertMaterial({
      color: 0x44ffaa, transparent: true, opacity: 0, side: THREE.DoubleSide
    });
    this.shieldMesh = new THREE.Mesh(shieldGeo, shieldMat);
    this.shieldMesh.position.set(0, 0.85, 0);
    this.group.add(this.shieldMesh);

    // Cast & receive shadows
    this.group.traverse(o => {
      if ((o as THREE.Mesh).isMesh) {
        o.castShadow = true;
        o.receiveShadow = true;
      }
    });
  }

  reset() {
    this.state = 'idle';
    this.laneIndex = 1;
    this.laneTarget = 1;
    this.posX = LANES[1];
    this.posY = GROUND_Y;
    this.jumpT = 0;
    this.rollTimer = 0;
    this.stumbleTimer = 0;
    this.animTime = 0;
    this.leanAngle = 0;
    this.lives = this.MAX_LIVES;
    this.hitFlash = 0;
    this.invincibleTimer = 0;
    this.powerUps = { magnetTimer: 0, shieldTimer: 0, multiplierTimer: 0, boostTimer: 0 };
    this.group.position.set(LANES[1], GROUND_Y, 0);
    this.group.rotation.set(0, 0, 0);
    this.group.scale.set(1, 1, 1);
    this.setIdlePose();
  }

  swipeLeft()  { if (this.laneTarget > 0) this.laneTarget--; }
  swipeRight() { if (this.laneTarget < 2) this.laneTarget++; }
  swipeUp() {
    if (this.state === 'running' || this.state === 'idle') {
      this.state = 'jumping';
      this.jumpT = 0;
    }
  }
  swipeDown() {
    if (this.state === 'jumping') { this.jumpT = 0.7; return; }
    if (this.state === 'running' || this.state === 'idle') {
      this.state = 'rolling';
      this.rollTimer = 0;
    }
  }

  hit(): boolean {
    if (this.invincibleTimer > 0) return false;
    if (this.powerUps.shieldTimer > 0) {
      this.powerUps.shieldTimer = 0;
      this.invincibleTimer = 1.5;
      return false;
    }
    this.lives--;
    this.hitFlash = 1;
    this.invincibleTimer = 1.5;
    if (this.lives <= 0) {
      this.state = 'dead';
      return true;
    }
    this.state = 'stumble';
    this.stumbleTimer = 0;
    return false;
  }

  update(dt: number, gameSpeed: number) {
    this.animTime += dt * (1 + gameSpeed * 0.05);
    this.hitFlash = Math.max(0, this.hitFlash - dt * 3);
    this.invincibleTimer = Math.max(0, this.invincibleTimer - dt);

    // Power-ups
    this.powerUps.magnetTimer     = Math.max(0, this.powerUps.magnetTimer     - dt);
    this.powerUps.shieldTimer     = Math.max(0, this.powerUps.shieldTimer     - dt);
    this.powerUps.multiplierTimer = Math.max(0, this.powerUps.multiplierTimer - dt);
    this.powerUps.boostTimer      = Math.max(0, this.powerUps.boostTimer      - dt);

    // Lane X
    const targetX = LANES[this.laneTarget];
    const dx = targetX - this.posX;
    const move = LANE_SWITCH_SPEED * dt;
    if (Math.abs(dx) > 0.01) {
      this.posX += Math.sign(dx) * Math.min(Math.abs(dx), move);
      this.leanAngle = Math.sign(dx) * -0.18;
    } else {
      this.posX = targetX;
      this.leanAngle *= (1 - 8 * dt);
    }

    // State
    switch (this.state) {
      case 'idle':
      case 'running':
        this.posY = GROUND_Y;
        break;
      case 'jumping':
        this.jumpT += dt / JUMP_DURATION;
        if (this.jumpT >= 1) {
          this.jumpT = 0;
          this.state = 'running';
          this.posY = GROUND_Y;
        } else {
          this.posY = GROUND_Y + 4 * JUMP_HEIGHT * this.jumpT * (1 - this.jumpT);
        }
        break;
      case 'rolling':
        this.posY = GROUND_Y;
        this.rollTimer += dt;
        if (this.rollTimer >= ROLL_DURATION) this.state = 'running';
        break;
      case 'stumble':
        this.posY = GROUND_Y;
        this.stumbleTimer += dt;
        if (this.stumbleTimer >= 0.8) this.state = 'running';
        break;
      case 'dead':
        this.posY = Math.max(this.posY - 5 * dt, -1.5);
        break;
    }

    this.group.position.set(this.posX, this.posY, 0);
    this.group.rotation.z = this.leanAngle;

    this.animate(dt, gameSpeed);
    this.updateShield();

    // Flash on hit
    if (this.hitFlash > 0) {
      const v = this.hitFlash > 0.5 ? 0.5 : 0;
      (this.bodyMat as any).emissive?.setHex(0xff0000 * v);
      this.bodyMat.emissive = new THREE.Color(v, 0, 0);
    } else {
      this.bodyMat.emissive.set(0, 0, 0);
    }
  }

  private updateShield() {
    const mat = this.shieldMesh.material as THREE.MeshLambertMaterial;
    if (this.powerUps.shieldTimer > 0) {
      mat.opacity = 0.25 + Math.sin(this.animTime * 5) * 0.1;
      mat.color.set(0x44ffaa);
    } else {
      mat.opacity = 0;
    }
  }

  private animate(dt: number, gameSpeed: number) {
    switch (this.state) {
      case 'idle':      this.setIdlePose(); break;
      case 'running':
      case 'stumble':   this.setRunPose(this.animTime * 4.5); break;
      case 'jumping':   this.setJumpPose(this.jumpT); break;
      case 'rolling':   this.setRollPose(); break;
      case 'dead':      this.setDeadPose(); break;
    }
  }

  setIdlePose() {
    const bob = Math.sin(this.animTime * 1.5) * 0.03;
    this.torso.position.y = 0.95 + bob;
    this.head.position.y  = 1.42 + bob;
    this.backpack.position.y = 0.95 + bob;
    this.torso.rotation.set(0, 0, 0);
    this.upperArmL.rotation.set(0.2, 0, 0);
    this.upperArmR.rotation.set(0.2, 0, 0);
    this.lowerArmL.rotation.set(0.3, 0, 0);
    this.lowerArmR.rotation.set(0.3, 0, 0);
    this.upperLegL.rotation.set(0, 0, 0);
    this.upperLegR.rotation.set(0, 0, 0);
    this.lowerLegL.rotation.set(0.05, 0, 0);
    this.lowerLegR.rotation.set(0.05, 0, 0);
    this.group.scale.set(1, 1, 1);
  }

  private setRunPose(phase: number) {
    const ls = Math.sin(phase) * 0.7;
    const as = Math.sin(phase + Math.PI) * 0.55;
    const bob = Math.abs(Math.sin(phase * 0.5)) * 0.06;

    this.torso.position.y = 0.95 + bob;
    this.head.position.y  = 1.42 + bob;
    this.backpack.position.y = 0.95 + bob;
    this.torso.rotation.x = -0.10;

    this.upperArmL.rotation.x = as - 0.1;
    this.upperArmR.rotation.x = -as - 0.1;
    this.lowerArmL.rotation.x = Math.max(0, as) * 0.4 + 0.2;
    this.lowerArmR.rotation.x = Math.max(0, -as) * 0.4 + 0.2;

    this.upperLegL.rotation.x = ls;
    this.upperLegR.rotation.x = -ls;
    this.lowerLegL.rotation.x = Math.max(0, -ls) * 0.5 + 0.05;
    this.lowerLegR.rotation.x = Math.max(0, ls) * 0.5 + 0.05;

    this.group.scale.set(1, 1, 1);
  }

  private setJumpPose(t: number) {
    const spread = Math.sin(t * Math.PI) * 0.5;
    this.torso.rotation.x = -0.15 + spread * 0.1;
    this.upperArmL.rotation.set(0, 0, spread + 0.4);
    this.upperArmR.rotation.set(0, 0, -spread - 0.4);
    this.lowerArmL.rotation.set(0.4, 0, 0);
    this.lowerArmR.rotation.set(0.4, 0, 0);
    const legBend = t < 0.5 ? t * 0.8 : (1 - t) * 0.8;
    this.upperLegL.rotation.x = legBend;
    this.upperLegR.rotation.x = legBend;
    this.lowerLegL.rotation.x = -legBend * 1.2;
    this.lowerLegR.rotation.x = -legBend * 1.2;
  }

  private setRollPose() {
    const curl = Math.sin((this.rollTimer / ROLL_DURATION) * Math.PI) * 0.5;
    this.torso.rotation.x = Math.PI / 2 * 0.45 + curl;
    this.upperArmL.rotation.set(1.2, 0, 0);
    this.upperArmR.rotation.set(1.2, 0, 0);
    this.lowerArmL.rotation.set(0.8, 0, 0);
    this.lowerArmR.rotation.set(0.8, 0, 0);
    this.upperLegL.rotation.set(1.4, 0, 0);
    this.upperLegR.rotation.set(1.4, 0, 0);
    this.lowerLegL.rotation.set(-1.0, 0, 0);
    this.lowerLegR.rotation.set(-1.0, 0, 0);
    this.group.scale.set(1, 0.65, 1);
    this.group.position.y = this.posY;
  }

  private setDeadPose() {
    this.torso.rotation.x = Math.PI / 2 * Math.min(1, this.stumbleTimer * 2);
    this.upperArmL.rotation.set(0.8, 0, 0.6);
    this.upperArmR.rotation.set(0.8, 0, -0.6);
    this.upperLegL.rotation.x = -0.4;
    this.upperLegR.rotation.x = 0.4;
  }

  getHitbox() {
    if (this.state === 'rolling') {
      return { x: this.posX, y: 0.3, z: 0, hw: 0.35, hh: 0.32, hd: 0.32 };
    }
    return { x: this.posX, y: 0.85, z: 0, hw: 0.32, hh: 0.85, hd: 0.28 };
  }

  get isAlive()     { return this.state !== 'dead'; }
  get isRolling()   { return this.state === 'rolling'; }
  get isJumping()   { return this.state === 'jumping'; }
  get magnetActive(){ return this.powerUps.magnetTimer > 0; }
  get shieldActive(){ return this.powerUps.shieldTimer > 0; }
  get multiplier()  { return this.powerUps.multiplierTimer > 0 ? 2 : 1; }
  get boostActive() { return this.powerUps.boostTimer > 0; }
}
