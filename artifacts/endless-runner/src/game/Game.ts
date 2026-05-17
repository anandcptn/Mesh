import * as THREE from 'three';
import { Player } from './Player';
import { World } from './World';
import { ObstacleManager } from './Obstacles';
import { ParticleSystem } from './Particles';
import {
  LANES, PLAYER_Z, BASE_SPEED, MAX_SPEED, SPEED_RAMP,
  CAMERA_OFFSET, CAMERA_LOOK_OFFSET, CAMERA_SMOOTH,
  COIN_VALUE, POWERUP_DURATION,
} from './constants';

export type GameState = 'menu' | 'playing' | 'paused' | 'gameover';

export interface GameStats {
  score: number;
  distance: number;
  coins: number;
  highScore: number;
  lives: number;
  multiplier: number;
  gameSpeed: number;
  powerUps: { magnetTimer: number; shieldTimer: number; multiplierTimer: number; boostTimer: number };
  message: string;
  messageTimer: number;
  isNewHigh: boolean;
}

export type StateListener = (state: GameState, stats: GameStats) => void;

export class Game {
  private renderer!: THREE.WebGLRenderer;
  private scene!: THREE.Scene;
  private camera!: THREE.PerspectiveCamera;
  private player!: Player;
  private world!: World;
  private obstacles!: ObstacleManager;
  private particles!: ParticleSystem;

  private state: GameState = 'menu';
  private stats: GameStats = this.defaultStats();

  private scrollZ = 0;
  private gameTime = 0;
  private gameSpeed = BASE_SPEED;
  private animFrame = 0;
  private lastTime = 0;

  // Camera
  private camPos = new THREE.Vector3(...Object.values(CAMERA_OFFSET));
  private camTarget = new THREE.Vector3(...Object.values(CAMERA_LOOK_OFFSET));
  private shakeAmount = 0;

  // Touch / keyboard
  private touchStartX = 0;
  private touchStartY = 0;
  private touchStartTime = 0;
  private touching = false;
  private readonly SWIPE_THRESH = 50;

  // Listeners
  private listeners: StateListener[] = [];

  // Trail timer
  private trailTimer = 0;
  private dustTimer = 0;
  private deathTimer = 0;
  private canRevive = true;

  init(canvas: HTMLCanvasElement) {
    const rect = canvas.getBoundingClientRect();
    const W = rect.width  || canvas.offsetWidth  || window.innerWidth;
    const H = rect.height || canvas.offsetHeight || window.innerHeight;

    this.renderer = new THREE.WebGLRenderer({ canvas, antialias: true, powerPreference: 'high-performance' });
    this.renderer.setPixelRatio(Math.min(window.devicePixelRatio, 2));
    this.renderer.setSize(W, H);
    this.renderer.shadowMap.enabled = true;
    this.renderer.shadowMap.type = THREE.PCFSoftShadowMap;
    this.renderer.toneMapping = THREE.ACESFilmicToneMapping;
    this.renderer.toneMappingExposure = 1.1;

    this.scene  = new THREE.Scene();
    this.camera = new THREE.PerspectiveCamera(60, W / H, 0.1, 200);
    this.camera.position.set(0, 6, 7.5);

    this.world     = new World(this.scene);
    this.player    = new Player();
    this.obstacles = new ObstacleManager(this.scene);
    this.particles = new ParticleSystem(this.scene);

    this.scene.add(this.player.group);

    this.setupInput(canvas);
    this.goToMenu();
    this.loop(0);
  }

  resize(w: number, h: number) {
    this.renderer.setSize(w, h);
    this.camera.aspect = w / h;
    this.camera.updateProjectionMatrix();
  }

  destroy() {
    cancelAnimationFrame(this.animFrame);
    this.renderer.dispose();
    this.listeners = [];
  }

  onStateChange(fn: StateListener) {
    this.listeners.push(fn);
    fn(this.state, { ...this.stats });
  }

  private emit() {
    this.listeners.forEach(fn => fn(this.state, { ...this.stats }));
  }

  private defaultStats(): GameStats {
    return {
      score: 0, distance: 0, coins: 0,
      highScore: this.loadHigh(),
      lives: 3, multiplier: 1, gameSpeed: BASE_SPEED,
      powerUps: { magnetTimer: 0, shieldTimer: 0, multiplierTimer: 0, boostTimer: 0 },
      message: '', messageTimer: 0, isNewHigh: false,
    };
  }

  private loadHigh(): number {
    try { return parseInt(localStorage.getItem('streetdash_high') || '0', 10); } catch { return 0; }
  }
  private saveHigh(v: number) {
    try { localStorage.setItem('streetdash_high', String(v)); } catch {}
  }

  // ── Game flow ───────────────────────────────────────────────────────────────
  goToMenu() {
    this.state = 'menu';
    this.player.reset();
    this.world.reset();
    this.obstacles.reset();
    this.particles.reset();
    this.scrollZ = 0;
    this.gameTime = 0;
    this.gameSpeed = BASE_SPEED;
    this.stats = { ...this.defaultStats() };
    this.deathTimer = 0;
    this.camera.position.set(0, 6, 7.5);
    this.emit();
  }

  startRun() {
    this.player.reset();
    this.obstacles.reset();
    this.particles.reset();
    this.scrollZ = 0;
    this.gameTime = 0;
    this.gameSpeed = BASE_SPEED;
    this.deathTimer = 0;
    this.canRevive = true;
    this.stats = { ...this.defaultStats() };
    this.player.state = 'running';
    this.state = 'playing';
    this.emit();
  }

  pauseGame() {
    if (this.state !== 'playing') return;
    this.state = 'paused';
    this.emit();
  }

  resumeGame() {
    if (this.state !== 'paused') return;
    this.state = 'playing';
    this.emit();
  }

  revivePlayer() {
    if (!this.canRevive || this.state !== 'gameover') return;
    this.canRevive = false;
    this.player.lives = 1;
    this.player.state = 'running';
    this.player.posY = 0;
    this.state = 'playing';
    this.deathTimer = 0;
    this.emit();
  }

  showMessage(msg: string, duration = 1.5) {
    this.stats.message = msg;
    this.stats.messageTimer = duration;
  }

  // ── Input setup ─────────────────────────────────────────────────────────────
  private setupInput(canvas: HTMLCanvasElement) {
    // Touch
    canvas.addEventListener('touchstart', (e) => {
      e.preventDefault();
      const t = e.changedTouches[0];
      this.touchStartX = t.clientX;
      this.touchStartY = t.clientY;
      this.touchStartTime = Date.now();
      this.touching = true;
    }, { passive: false });

    canvas.addEventListener('touchend', (e) => {
      e.preventDefault();
      if (!this.touching) return;
      this.touching = false;
      const t = e.changedTouches[0];
      this.handleSwipe(t.clientX - this.touchStartX, t.clientY - this.touchStartY, Date.now() - this.touchStartTime);
    }, { passive: false });

    // Mouse (desktop testing)
    canvas.addEventListener('mousedown', (e) => {
      this.touchStartX = e.clientX;
      this.touchStartY = e.clientY;
      this.touchStartTime = Date.now();
      this.touching = true;
    });
    canvas.addEventListener('mouseup', (e) => {
      if (!this.touching) return;
      this.touching = false;
      this.handleSwipe(e.clientX - this.touchStartX, e.clientY - this.touchStartY, Date.now() - this.touchStartTime);
    });

    // Keyboard
    window.addEventListener('keydown', (e) => {
      if (this.state === 'menu' || this.state === 'gameover') { this.startRun(); return; }
      if (this.state === 'paused') { this.resumeGame(); return; }
      if (this.state !== 'playing') return;
      switch (e.key) {
        case 'ArrowLeft':  case 'a': this.player.swipeLeft();  break;
        case 'ArrowRight': case 'd': this.player.swipeRight(); break;
        case 'ArrowUp':    case 'w': case ' ': this.player.swipeUp();   break;
        case 'ArrowDown':  case 's': this.player.swipeDown();  break;
        case 'Escape':               this.pauseGame(); break;
      }
    });
  }

  private handleSwipe(dx: number, dy: number, ms: number) {
    // Any state: tap/swipe to advance menus
    if (this.state === 'menu') { this.startRun(); return; }
    if (this.state === 'gameover') { this.startRun(); return; }
    if (this.state === 'paused') { this.resumeGame(); return; }
    if (this.state !== 'playing') return;

    const adx = Math.abs(dx), ady = Math.abs(dy);
    if (adx < 15 && ady < 15 && ms < 200) { this.player.swipeUp(); return; }
    if (ms > 600) return;

    if (adx > ady && adx > this.SWIPE_THRESH) {
      if (dx > 0) this.player.swipeRight();
      else        this.player.swipeLeft();
    } else if (ady > this.SWIPE_THRESH) {
      if (dy < 0) this.player.swipeUp();
      else        this.player.swipeDown();
    }
  }

  // ── Main loop ───────────────────────────────────────────────────────────────
  private loop = (now: number) => {
    this.animFrame = requestAnimationFrame(this.loop);
    const dt = Math.min((now - this.lastTime) / 1000, 0.05);
    this.lastTime = now;
    if (dt <= 0) { this.renderer.render(this.scene, this.camera); return; }

    if (this.state === 'playing') this.tick(dt);
    else if (this.state === 'menu') this.tickMenu(dt);

    this.updateCamera(dt);
    this.particles.update(dt);
    this.renderer.render(this.scene, this.camera);
  };

  private tickMenu(dt: number) {
    this.gameTime += dt;
    this.world.update(dt, this.scrollZ, this.gameTime);
    this.player.animTime += dt;
    this.player.setIdlePose?.();
  }

  private tick(dt: number) {
    this.gameTime += dt;

    // Speed ramp
    const t = Math.min(this.gameTime / SPEED_RAMP, 1);
    this.gameSpeed = BASE_SPEED + (MAX_SPEED - BASE_SPEED) * (1 - Math.exp(-t * 3));
    const speed = this.gameSpeed * (this.player.boostActive ? 1.5 : 1);

    // Scroll
    this.scrollZ -= speed * dt;
    this.stats.distance += speed * dt;

    // Update world
    this.world.update(dt, this.scrollZ, this.gameTime);

    // Shift player group Z to follow scroll
    this.player.group.position.z = this.scrollZ;

    // Update player
    this.player.update(dt, this.gameSpeed);

    // Obstacles
    const difficulty = Math.min(this.gameTime / 120, 1);
    // Shift obstacle positions with scroll
    this.obstacles.update(dt, this.scrollZ, speed, difficulty);
    // Sync obstacle positions relative to scrollZ
    this.obstacles.obstacles.forEach(o => {
      (o.mesh as THREE.Object3D).position.z = o.z - this.scrollZ + this.player.group.position.z;
    });
    this.obstacles.pickups.forEach(p => {
      (p.mesh as THREE.Object3D).position.z = p.z - this.scrollZ + this.player.group.position.z;
    });

    // Collision checks
    if (this.player.isAlive) {
      this.checkCollisions();
    }

    // Score
    this.stats.score = Math.floor(this.stats.distance) + this.stats.coins * COIN_VALUE;
    this.stats.score *= this.player.multiplier;
    this.stats.lives       = this.player.lives;
    this.stats.multiplier  = this.player.multiplier;
    this.stats.gameSpeed   = this.gameSpeed;
    this.stats.powerUps    = { ...this.player.powerUps };

    if (this.stats.messageTimer > 0) this.stats.messageTimer -= dt;

    // Effects
    this.spawnEffects(dt);

    // Dead player
    if (!this.player.isAlive) {
      this.deathTimer += dt;
      if (this.deathTimer > 2.0) this.onGameOver();
    }

    // Camera shake decay
    this.shakeAmount = Math.max(0, this.shakeAmount - dt * 3);

    this.emit();
  }

  private checkCollisions() {
    const hb = this.player.getHitbox();
    // Obstacle hit
    if (this.obstacles.checkObstacleHit(hb.x, hb.y, hb.hw, hb.hh, hb.hd, this.player.isRolling)) {
      const died = this.player.hit();
      this.shakeAmount = 0.6;
      this.particles.explosion(new THREE.Vector3(hb.x, 1, this.player.group.position.z));
      if (died) this.onGameOver();
    }

    // Coins
    const coinRadius = this.player.magnetActive ? 5.5 : 0;
    const coins = this.obstacles.collectCoins(hb.x, hb.y, 0, coinRadius);
    coins.forEach(c => {
      this.stats.coins++;
      this.stats.score += COIN_VALUE * this.player.multiplier;
      this.particles.coinCollect(new THREE.Vector3(c.x, c.y, c.z - this.scrollZ + this.player.group.position.z));
    });

    // Magnet pull
    if (this.player.magnetActive) {
      this.obstacles.magnetPull(hb.x, hb.y, 0, 12, 0.016);
    }

    // Power-ups
    const pup = this.obstacles.collectPowerUp(hb.x, hb.y, 0);
    if (pup) {
      const c = new THREE.Vector3(pup.x, pup.y, pup.z - this.scrollZ + this.player.group.position.z);
      switch (pup.type) {
        case 'magnet':
          this.player.powerUps.magnetTimer     = POWERUP_DURATION;
          this.showMessage('MAGNET!', 1.5);
          this.particles.powerUpGlow(c, new THREE.Color(0x4488ff));
          break;
        case 'shield':
          this.player.powerUps.shieldTimer     = POWERUP_DURATION;
          this.showMessage('SHIELD!', 1.5);
          this.particles.powerUpGlow(c, new THREE.Color(0x44ff88));
          break;
        case 'multiplier':
          this.player.powerUps.multiplierTimer = POWERUP_DURATION;
          this.showMessage('2x SCORE!', 1.5);
          this.particles.powerUpGlow(c, new THREE.Color(0xff44cc));
          break;
        case 'boost':
          this.player.powerUps.boostTimer      = POWERUP_DURATION;
          this.showMessage('SPEED BOOST!', 1.5);
          this.particles.powerUpGlow(c, new THREE.Color(0xff8800));
          break;
      }
    }
  }

  private spawnEffects(dt: number) {
    const pz = this.player.group.position.z;
    const px = this.player.posX;

    // Dust trail while running
    if (this.player.state === 'running' || this.player.state === 'stumble') {
      this.dustTimer += dt;
      if (this.dustTimer > 0.10) {
        this.dustTimer = 0;
        const color = this.player.boostActive
          ? new THREE.Color(1, 0.5, 0.1)
          : new THREE.Color(0.7, 0.65, 0.55);
        this.particles.trail(new THREE.Vector3(px, 0.05, pz + 0.3), color);
      }
    }

    // Speed lines during boost
    if (this.player.boostActive) {
      this.trailTimer += dt;
      if (this.trailTimer > 0.12) {
        this.trailTimer = 0;
        this.particles.speedLines(new THREE.Vector3(px + (Math.random()-0.5)*3, 1+Math.random(), pz));
      }
    }
  }

  private onGameOver() {
    if (this.state === 'gameover') return;
    this.state = 'gameover';
    this.stats.isNewHigh = this.stats.score > this.stats.highScore;
    if (this.stats.isNewHigh) {
      this.stats.highScore = this.stats.score;
      this.saveHigh(this.stats.score);
    }
    this.emit();
  }

  // ── Camera ──────────────────────────────────────────────────────────────────
  private updateCamera(dt: number) {
    let targetPosZ = this.player.group.position.z + CAMERA_OFFSET.z;
    let targetPos  = new THREE.Vector3(
      this.player.posX * 0.15,
      CAMERA_OFFSET.y,
      targetPosZ
    );
    let targetLook = new THREE.Vector3(
      this.player.posX * 0.05,
      CAMERA_LOOK_OFFSET.y,
      this.player.group.position.z + CAMERA_LOOK_OFFSET.z
    );

    // Shake
    if (this.shakeAmount > 0) {
      targetPos.x += (Math.random() - 0.5) * this.shakeAmount * 0.4;
      targetPos.y += (Math.random() - 0.5) * this.shakeAmount * 0.2;
    }

    const k = Math.min(CAMERA_SMOOTH * dt, 1);
    this.camPos.lerp(targetPos, k);
    this.camTarget.lerp(targetLook, k);
    this.camera.position.copy(this.camPos);
    this.camera.lookAt(this.camTarget);
  }
}
