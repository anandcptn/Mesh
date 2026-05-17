import * as THREE from 'three';
import { LANES, COLORS } from './constants';

// One tile of the endless road
interface Chunk {
  group: THREE.Group;
  zStart: number;
  length: number;
}

export class World {
  scene: THREE.Scene;
  private chunks: Chunk[] = [];
  private scrollZ = 0;
  private nextChunkZ = 0;
  private readonly CHUNK_LENGTH = 80;
  private readonly VISIBLE_CHUNKS = 5;

  // Road texture scroll
  roadMeshes: THREE.Mesh[] = [];
  private roadMat!: THREE.MeshLambertMaterial;

  // Lighting
  sun!: THREE.DirectionalLight;
  ambient!: THREE.AmbientLight;
  private timeOfDay = 0; // 0..1

  private chunkIndex = 0;
  private readonly rng: () => number;
  private seed = 42;

  constructor(scene: THREE.Scene) {
    this.scene = scene;
    this.rng = () => {
      this.seed = (this.seed * 16807 + 0) % 2147483647;
      return (this.seed - 1) / 2147483646;
    };
    this.setupLights();
    this.setupFog();
  }

  private setupLights() {
    this.ambient = new THREE.AmbientLight(0x404060, 0.6);
    this.scene.add(this.ambient);

    this.sun = new THREE.DirectionalLight(0xfff0d0, 1.2);
    this.sun.position.set(-20, 40, 10);
    this.sun.castShadow = true;
    this.sun.shadow.mapSize.width  = 1024;
    this.sun.shadow.mapSize.height = 1024;
    this.sun.shadow.camera.left   = -30;
    this.sun.shadow.camera.right  =  30;
    this.sun.shadow.camera.top    =  20;
    this.sun.shadow.camera.bottom = -20;
    this.sun.shadow.camera.near   = 1;
    this.sun.shadow.camera.far    = 100;
    this.sun.shadow.bias = -0.002;
    this.scene.add(this.sun);

    // Subtle rim light from front
    const rim = new THREE.DirectionalLight(0x4488ff, 0.3);
    rim.position.set(0, 5, 10);
    this.scene.add(rim);
  }

  private setupFog() {
    this.scene.fog = new THREE.Fog(0x1a2a4a, 40, 130);
    this.scene.background = new THREE.Color(0x1a2a4a);
  }

  reset() {
    this.chunks.forEach(c => this.scene.remove(c.group));
    this.chunks = [];
    this.scrollZ = 0;
    this.nextChunkZ = 0;
    this.chunkIndex = 0;
    this.seed = 42;
    this.timeOfDay = 0.25;

    // Spawn initial chunks
    for (let i = 0; i < this.VISIBLE_CHUNKS; i++) this.spawnChunk();
  }

  update(dt: number, scrollZ: number, gameTime: number) {
    this.scrollZ = scrollZ;

    // Day/night cycle (very slow)
    this.timeOfDay = (Math.sin(gameTime * 0.008) * 0.5 + 0.5);
    this.updateLighting();

    // Move sun with camera
    this.sun.position.z = scrollZ - 20;

    // Spawn new chunks ahead
    while (this.nextChunkZ > scrollZ - this.CHUNK_LENGTH * this.VISIBLE_CHUNKS) {
      this.spawnChunk();
    }

    // Cull far-behind chunks
    this.chunks = this.chunks.filter(c => {
      if (c.zStart > scrollZ + this.CHUNK_LENGTH * 2) {
        this.scene.remove(c.group);
        return false;
      }
      return true;
    });
  }

  private updateLighting() {
    // Day: bright warm; Night: dark cool
    const t = this.timeOfDay;
    const ambR = 0.2 + t * 0.4;
    const ambB = 0.3 + (1 - t) * 0.2;
    this.ambient.color.setRGB(ambR, ambR * 0.9, ambB);
    this.ambient.intensity = 0.4 + t * 0.3;

    const sunInt = 0.3 + t * 1.0;
    this.sun.intensity = sunInt;
    this.sun.color.setRGB(1.0, 0.9 + t * 0.1, 0.7 + t * 0.2);

    // Fog colour
    const fogR = 0.08 + t * 0.3;
    const fogG = 0.10 + t * 0.35;
    const fogB = 0.18 + t * 0.45;
    (this.scene.fog as THREE.Fog).color.setRGB(fogR, fogG, fogB);
    this.scene.background = new THREE.Color(fogR * 0.7, fogG * 0.8, fogB);
  }

  private spawnChunk() {
    const z = this.nextChunkZ;
    const group = new THREE.Group();

    this.buildRoad(group, z);
    this.buildBuildings(group, z);
    this.buildStreetDecos(group, z);

    this.scene.add(group);
    this.chunks.push({ group, zStart: z, length: this.CHUNK_LENGTH });
    this.nextChunkZ = z - this.CHUNK_LENGTH;
    this.chunkIndex++;
  }

  private buildRoad(group: THREE.Group, zStart: number) {
    const len = this.CHUNK_LENGTH;
    const halfZ = len / 2;

    // Asphalt road
    const roadGeo = new THREE.PlaneGeometry(10, len, 1, 20);
    const roadMat = new THREE.MeshLambertMaterial({ color: 0x202228 });
    const road = new THREE.Mesh(roadGeo, roadMat);
    road.rotation.x = -Math.PI / 2;
    road.position.set(0, -0.01, zStart - halfZ);
    road.receiveShadow = true;
    group.add(road);

    // Left sidewalk
    const swMat = new THREE.MeshLambertMaterial({ color: 0x484858 });
    const swL = new THREE.Mesh(new THREE.BoxGeometry(5, 0.12, len), swMat);
    swL.position.set(-7.5, 0.06, zStart - halfZ);
    swL.receiveShadow = true;
    group.add(swL);

    const swR = new THREE.Mesh(new THREE.BoxGeometry(5, 0.12, len), swMat);
    swR.position.set(7.5, 0.06, zStart - halfZ);
    swR.receiveShadow = true;
    group.add(swR);

    // Lane dividers (dashed lines)
    const dashMat = new THREE.MeshLambertMaterial({ color: 0xffd700 });
    const DASH_LEN = 3, GAP = 5;
    const dashGeo = new THREE.BoxGeometry(0.12, 0.02, DASH_LEN);
    for (let dz = 0; dz > -len; dz -= (DASH_LEN + GAP)) {
      for (const laneX of [-3, 3]) {
        const dash = new THREE.Mesh(dashGeo, dashMat);
        dash.position.set(laneX, 0.01, zStart + dz - DASH_LEN / 2);
        group.add(dash);
      }
    }

    // Side curbs
    const curbMat = new THREE.MeshLambertMaterial({ color: 0x888898 });
    const curbGeo = new THREE.BoxGeometry(0.18, 0.14, len);
    [-5.09, 5.09].forEach(cx => {
      const curb = new THREE.Mesh(curbGeo, curbMat);
      curb.position.set(cx, 0.07, zStart - halfZ);
      group.add(curb);
    });
  }

  private buildBuildings(group: THREE.Group, zStart: number) {
    const count = 3 + Math.floor(this.rng() * 2);
    const spacing = this.CHUNK_LENGTH / count;

    for (let i = 0; i < count; i++) {
      const z = zStart - i * spacing - spacing * 0.5;
      const variant = Math.floor(this.rng() * 4);
      const height = 5 + this.rng() * 18;
      const width  = 4 + this.rng() * 4;
      const depth  = 4 + this.rng() * 4;

      const colors = [0x1a2030, 0x252535, 0x1e2e3e, 0x2a2a3a];
      const bMat = new THREE.MeshLambertMaterial({ color: colors[variant] });

      // Left building
      const bL = new THREE.Mesh(new THREE.BoxGeometry(width, height, depth), bMat);
      bL.position.set(-(10 + width / 2), height / 2, z + (this.rng() - 0.5) * 4);
      bL.castShadow = true;
      group.add(bL);

      // Neon trim accent
      if (this.rng() > 0.5) {
        const neonColors = [0x00ffff, 0xff00cc, 0xffee00, 0x00ff88];
        const nc = neonColors[Math.floor(this.rng() * 4)];
        const trimMat = new THREE.MeshLambertMaterial({ color: nc, emissive: new THREE.Color(nc).multiplyScalar(0.4) });
        const trim = new THREE.Mesh(new THREE.BoxGeometry(width + 0.1, 0.2, 0.2), trimMat);
        trim.position.set(0, height * 0.6, depth / 2 + 0.1);
        bL.add(trim);
      }

      // Windows grid
      this.addWindows(bL, width, height, depth);

      // Right building (mirror)
      const bR = bL.clone();
      bR.position.set(10 + width / 2, height / 2, z + (this.rng() - 0.5) * 4);
      group.add(bR);
    }
  }

  private addWindows(building: THREE.Mesh, w: number, h: number, d: number) {
    const winMat = new THREE.MeshLambertMaterial({
      color: 0x88aacc,
      emissive: new THREE.Color(0x334466).multiplyScalar(this.rng() > 0.6 ? 0.6 : 0.1),
    });
    const cols = Math.floor(w / 1.2);
    const rows = Math.floor(h / 1.5);
    const winGeo = new THREE.BoxGeometry(0.5, 0.6, 0.05);

    for (let row = 1; row < rows - 1; row++) {
      for (let col = 0; col < cols; col++) {
        const wx = -w / 2 + (col + 0.5) * (w / cols) + 0.2;
        const wy = -h / 2 + (row + 0.5) * (h / rows);
        const win = new THREE.Mesh(winGeo, winMat);
        win.position.set(wx, wy, d / 2 + 0.03);
        building.add(win);
      }
    }
  }

  private buildStreetDecos(group: THREE.Group, zStart: number) {
    // Lamp posts every 12 units
    for (let z = zStart - 4; z > zStart - this.CHUNK_LENGTH; z -= 12) {
      this.addLampPost(group, -5.5, z);
      this.addLampPost(group,  5.5, z);
    }

    // Occasional billboard
    if (this.rng() > 0.65) {
      const bz = zStart - this.rng() * this.CHUNK_LENGTH * 0.8;
      const side = this.rng() > 0.5 ? -10 : 10;
      this.addBillboard(group, side, bz);
    }

    // Trees between lamp posts
    for (let z = zStart - 8; z > zStart - this.CHUNK_LENGTH; z -= 16) {
      if (this.rng() > 0.4) this.addTree(group, -6 + (this.rng() - 0.5), z + (this.rng() - 0.5) * 3);
      if (this.rng() > 0.4) this.addTree(group,  6 + (this.rng() - 0.5), z + (this.rng() - 0.5) * 3);
    }
  }

  private addLampPost(group: THREE.Group, x: number, z: number) {
    const poleMat = new THREE.MeshLambertMaterial({ color: 0x778899 });
    const pole = new THREE.Mesh(new THREE.CylinderGeometry(0.06, 0.08, 4, 6), poleMat);
    pole.position.set(x, 2, z);
    pole.castShadow = true;
    group.add(pole);

    // Arm
    const arm = new THREE.Mesh(new THREE.BoxGeometry(0.8, 0.07, 0.07), poleMat);
    arm.position.set(x < 0 ? 0.3 : -0.3, 4, z);
    group.add(arm);

    // Light bulb
    const bulbMat = new THREE.MeshLambertMaterial({ color: 0xfff8e0, emissive: new THREE.Color(0xfff8e0).multiplyScalar(0.8) });
    const bulb = new THREE.Mesh(new THREE.SphereGeometry(0.12, 6, 6), bulbMat);
    bulb.position.set(x < 0 ? 0.7 : -0.7, 3.9, z);
    group.add(bulb);

    // Point light (cheap, no shadow)
    const light = new THREE.PointLight(0xfff0a0, 0.8, 8);
    light.position.set(x < 0 ? 0.7 : -0.7, 3.8, z);
    group.add(light);
  }

  private addBillboard(group: THREE.Group, x: number, z: number) {
    const poleMat = new THREE.MeshLambertMaterial({ color: 0x556677 });
    const pole = new THREE.Mesh(new THREE.CylinderGeometry(0.1, 0.12, 6, 8), poleMat);
    pole.position.set(x, 3, z);
    group.add(pole);

    const colors = [0xff2244, 0x2244ff, 0x22cc44, 0xffaa00];
    const c = colors[Math.floor(this.rng() * 4)];
    const boardMat = new THREE.MeshLambertMaterial({
      color: c,
      emissive: new THREE.Color(c).multiplyScalar(0.2)
    });
    const board = new THREE.Mesh(new THREE.BoxGeometry(4, 2, 0.15), boardMat);
    board.position.set(x, 7, z);
    group.add(board);
  }

  private addTree(group: THREE.Group, x: number, z: number) {
    const trunkMat = new THREE.MeshLambertMaterial({ color: 0x553322 });
    const trunk = new THREE.Mesh(new THREE.CylinderGeometry(0.12, 0.18, 1.2, 6), trunkMat);
    trunk.position.set(x, 0.6, z);
    group.add(trunk);

    const h = 1.2 + this.rng() * 1.5;
    const leafMat = new THREE.MeshLambertMaterial({ color: this.rng() > 0.3 ? 0x1a4a2a : 0x2a6a3a });
    const leaves = new THREE.Mesh(new THREE.ConeGeometry(0.7, h, 7), leafMat);
    leaves.position.set(x, 1.2 + h / 2, z);
    leaves.castShadow = true;
    group.add(leaves);
  }
}
