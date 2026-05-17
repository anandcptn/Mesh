export const LANES = [-3, 0, 3] as const;
export const LANE_COUNT = 3;
export const GROUND_Y = 0;
export const PLAYER_Z = -2;

export const JUMP_HEIGHT = 4.5;
export const JUMP_DURATION = 0.72;
export const ROLL_DURATION = 0.65;
export const LANE_SWITCH_SPEED = 14;

export const BASE_SPEED = 9;
export const MAX_SPEED = 28;
export const SPEED_RAMP = 180; // seconds to reach max

export const COIN_VALUE = 10;
export const COIN_COLLECT_RADIUS = 1.1;

export const POWERUP_DURATION = 8;
export const MAGNET_RADIUS = 7;

export const SHADOW_MAP_SIZE = 1024;

export const CAMERA_OFFSET = { x: 0, y: 6, z: 7.5 };
export const CAMERA_LOOK_OFFSET = { x: 0, y: 1.5, z: -10 };
export const CAMERA_SMOOTH = 7;

export const COLORS = {
  sky_top: 0x1a3a6e,
  sky_horizon: 0x4a7ec8,
  road: 0x222428,
  road_line: 0xffd700,
  sidewalk: 0x555566,
  building_a: 0x2a2a3a,
  building_b: 0x1e2e3e,
  neon_cyan: 0x00ffff,
  neon_pink: 0xff00cc,
  neon_yellow: 0xffee00,
  coin: 0xffd700,
  player_body: 0x2255cc,
  player_skin: 0xf5c090,
  player_shoe: 0x111111,
  obstacle_red: 0xdd2211,
  obstacle_orange: 0xff7700,
  obstacle_blue: 0x1144cc,
  powerup_magnet: 0x4488ff,
  powerup_shield: 0x44ff88,
  powerup_multiplier: 0xff44cc,
  powerup_boost: 0xff8800,
} as const;
