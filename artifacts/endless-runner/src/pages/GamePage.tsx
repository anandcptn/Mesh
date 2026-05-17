import { useEffect, useRef, useState, useCallback } from 'react';
import { Game, GameState, GameStats } from '../game/Game';
import { POWERUP_DURATION } from '../game/constants';

const gameInstance = new Game();

function HeartIcon({ filled }: { filled: boolean }) {
  return (
    <svg width="28" height="26" viewBox="0 0 28 26" fill="none">
      <path
        d="M14 23.5S2 15.5 2 8a6 6 0 0112 0 6 6 0 0112 0c0 7.5-12 15.5-12 15.5z"
        fill={filled ? '#ff3344' : '#444455'}
        stroke={filled ? '#ff6677' : '#666677'}
        strokeWidth="1.5"
      />
    </svg>
  );
}

function PowerBar({ timer, label, color }: { timer: number; label: string; color: string }) {
  if (timer <= 0) return null;
  const frac = Math.min(timer / POWERUP_DURATION, 1);
  return (
    <div className="flex items-center gap-1 text-xs">
      <span className="font-bold w-8" style={{ color }}>{label}</span>
      <div className="w-20 h-2 rounded-full bg-black/50">
        <div
          className="h-full rounded-full transition-all"
          style={{ width: `${frac * 100}%`, background: color }}
        />
      </div>
      <span style={{ color }} className="w-4 text-right">{Math.ceil(timer)}s</span>
    </div>
  );
}

function HUD({ stats, onPause }: { stats: GameStats; onPause: () => void }) {
  return (
    <div className="absolute inset-0 pointer-events-none select-none">
      {/* Score - top center */}
      <div className="absolute top-0 left-1/2 -translate-x-1/2 mt-4 text-center pointer-events-none">
        <div className="bg-black/50 rounded-2xl px-5 py-2 backdrop-blur-sm">
          <div className="text-3xl font-black text-yellow-300 tabular-nums tracking-wide"
               style={{ textShadow: '0 0 10px rgba(255,220,0,0.5)' }}>
            {stats.score.toLocaleString()}
          </div>
          {stats.multiplier > 1 && (
            <div className="text-xs text-fuchsia-400 font-bold">×{stats.multiplier} MULTIPLIER</div>
          )}
        </div>
      </div>

      {/* Lives - top left */}
      <div className="absolute top-4 left-4 flex gap-1">
        {Array.from({ length: 3 }).map((_, i) => (
          <HeartIcon key={i} filled={i < stats.lives} />
        ))}
      </div>

      {/* Pause button - top right */}
      <div className="absolute top-4 right-4 pointer-events-auto">
        <button
          onClick={onPause}
          className="bg-black/60 backdrop-blur-sm text-white rounded-xl w-12 h-12 text-lg font-bold
                     flex items-center justify-center border border-white/20 active:scale-95 transition-transform"
        >
          ⏸
        </button>
      </div>

      {/* Distance - top right below pause */}
      <div className="absolute top-20 right-4 text-right text-sm text-blue-200 font-semibold"
           style={{ textShadow: '0 1px 4px rgba(0,0,0,0.8)' }}>
        {Math.floor(stats.distance)} m
      </div>

      {/* Coins - below score */}
      <div className="absolute top-28 left-1/2 -translate-x-1/2 text-yellow-300 text-sm font-bold"
           style={{ textShadow: '0 0 8px rgba(255,220,0,0.6)' }}>
        🪙 {stats.coins}
      </div>

      {/* Power-up bars - bottom left */}
      <div className="absolute bottom-8 left-4 flex flex-col gap-1 bg-black/40 rounded-xl p-2 backdrop-blur-sm">
        <PowerBar timer={stats.powerUps.magnetTimer}     label="MAG" color="#4488ff" />
        <PowerBar timer={stats.powerUps.shieldTimer}     label="SHD" color="#44ff88" />
        <PowerBar timer={stats.powerUps.multiplierTimer} label="×2"  color="#ff44cc" />
        <PowerBar timer={stats.powerUps.boostTimer}      label="BST" color="#ff8800" />
      </div>

      {/* Mid-screen message */}
      {stats.message && stats.messageTimer > 0 && (
        <div
          className="absolute left-1/2 top-1/3 -translate-x-1/2 -translate-y-1/2
                     text-4xl font-black text-yellow-300 text-center pointer-events-none"
          style={{
            textShadow: '0 0 20px rgba(255,220,0,0.8), 0 2px 6px rgba(0,0,0,0.9)',
            opacity: Math.min(stats.messageTimer / 0.5, 1),
          }}
        >
          {stats.message}
        </div>
      )}
    </div>
  );
}

function MainMenuOverlay({ highScore, onPlay }: { highScore: number; onPlay: () => void }) {
  return (
    <div className="absolute inset-0 flex flex-col items-center justify-center bg-black/60 backdrop-blur-sm">
      {/* Title */}
      <div className="mb-2 text-center">
        <h1 className="text-6xl font-black text-yellow-300 tracking-widest"
            style={{ textShadow: '0 0 30px rgba(255,220,0,0.7), 0 4px 10px rgba(0,0,0,0.9)' }}>
          STREET
        </h1>
        <h1 className="text-6xl font-black text-cyan-300 tracking-widest -mt-3"
            style={{ textShadow: '0 0 30px rgba(0,220,255,0.7), 0 4px 10px rgba(0,0,0,0.9)' }}>
          DASH
        </h1>
      </div>

      {highScore > 0 && (
        <div className="mb-6 text-blue-200 text-sm font-semibold">
          BEST: {highScore.toLocaleString()}
        </div>
      )}

      <button
        onClick={onPlay}
        className="px-12 py-4 text-2xl font-black text-white rounded-2xl shadow-2xl
                   transition-all active:scale-95 hover:scale-105"
        style={{
          background: 'linear-gradient(135deg, #22cc44, #118833)',
          boxShadow: '0 0 30px rgba(34,200,68,0.5), 0 8px 20px rgba(0,0,0,0.5)',
        }}
      >
        PLAY
      </button>

      <div className="mt-8 text-center text-white/50 text-xs max-w-xs">
        <p>Swipe or use arrow keys to move</p>
        <p className="mt-1">↑ Jump &nbsp;↓ Roll &nbsp;← → Switch lane</p>
      </div>
    </div>
  );
}

function PauseOverlay({ onResume, onRestart, onMenu }: {
  onResume: () => void; onRestart: () => void; onMenu: () => void;
}) {
  return (
    <div className="absolute inset-0 flex flex-col items-center justify-center bg-black/70 backdrop-blur-sm">
      <h2 className="text-5xl font-black text-white mb-8"
          style={{ textShadow: '0 2px 10px rgba(0,0,0,0.9)' }}>PAUSED</h2>
      <div className="flex flex-col gap-4 w-56">
        <button onClick={onResume}
          className="py-4 text-xl font-bold text-white rounded-2xl active:scale-95 transition-transform"
          style={{ background: 'linear-gradient(135deg, #22cc44, #118833)', boxShadow: '0 4px 15px rgba(34,200,68,0.4)' }}>
          RESUME
        </button>
        <button onClick={onRestart}
          className="py-4 text-xl font-bold text-white rounded-2xl active:scale-95 transition-transform"
          style={{ background: 'linear-gradient(135deg, #ee7722, #bb4411)', boxShadow: '0 4px 15px rgba(238,120,34,0.4)' }}>
          RESTART
        </button>
        <button onClick={onMenu}
          className="py-4 text-xl font-bold text-white rounded-2xl active:scale-95 transition-transform bg-white/10 border border-white/20">
          MAIN MENU
        </button>
      </div>
    </div>
  );
}

function GameOverOverlay({ stats, canRevive, onRestart, onRevive, onMenu }: {
  stats: GameStats; canRevive: boolean;
  onRestart: () => void; onRevive: () => void; onMenu: () => void;
}) {
  return (
    <div className="absolute inset-0 flex flex-col items-center justify-center bg-black/75 backdrop-blur-sm">
      <h2 className="text-5xl font-black mb-1"
          style={{ color: '#ff3344', textShadow: '0 0 20px rgba(255,50,68,0.6), 0 2px 8px rgba(0,0,0,0.9)' }}>
        GAME OVER
      </h2>
      {stats.isNewHigh && (
        <div className="text-yellow-300 font-black text-2xl mb-2 animate-bounce">
          🏆 NEW BEST!
        </div>
      )}

      <div className="my-4 bg-black/50 rounded-2xl px-8 py-4 text-center border border-white/10">
        <div className="text-3xl font-black text-yellow-300">{stats.score.toLocaleString()}</div>
        <div className="text-xs text-white/60 mt-1">SCORE</div>
        <div className="mt-2 flex gap-6 text-sm text-white/80">
          <div className="text-center">
            <div className="font-bold">{Math.floor(stats.distance)} m</div>
            <div className="text-white/50 text-xs">DISTANCE</div>
          </div>
          <div className="text-center">
            <div className="font-bold text-yellow-300">{stats.coins}</div>
            <div className="text-white/50 text-xs">COINS</div>
          </div>
          <div className="text-center">
            <div className="font-bold text-blue-200">{stats.highScore.toLocaleString()}</div>
            <div className="text-white/50 text-xs">BEST</div>
          </div>
        </div>
      </div>

      <div className="flex flex-col gap-3 w-56">
        {canRevive && (
          <button onClick={onRevive}
            className="py-3 text-lg font-bold text-white rounded-2xl active:scale-95 transition-transform"
            style={{ background: 'linear-gradient(135deg, #ff8800, #cc5500)', boxShadow: '0 4px 15px rgba(255,136,0,0.4)' }}>
            REVIVE (×1)
          </button>
        )}
        <button onClick={onRestart}
          className="py-3 text-lg font-bold text-white rounded-2xl active:scale-95 transition-transform"
          style={{ background: 'linear-gradient(135deg, #22cc44, #118833)', boxShadow: '0 4px 15px rgba(34,200,68,0.4)' }}>
          PLAY AGAIN
        </button>
        <button onClick={onMenu}
          className="py-3 text-lg font-bold text-white rounded-2xl active:scale-95 transition-transform bg-white/10 border border-white/20">
          MAIN MENU
        </button>
      </div>
    </div>
  );
}

export default function GamePage() {
  const canvasRef   = useRef<HTMLCanvasElement>(null);
  const containerRef= useRef<HTMLDivElement>(null);
  const [gameState, setGameState] = useState<GameState>('menu');
  const [stats, setStats]         = useState<GameStats>({
    score: 0, distance: 0, coins: 0, highScore: 0,
    lives: 3, multiplier: 1, gameSpeed: 9,
    powerUps: { magnetTimer: 0, shieldTimer: 0, multiplierTimer: 0, boostTimer: 0 },
    message: '', messageTimer: 0, isNewHigh: false,
  });
  const [canRevive, setCanRevive] = useState(true);
  const initDone = useRef(false);
  const [webglError, setWebglError] = useState(false);

  useEffect(() => {
    if (!canvasRef.current || !containerRef.current || initDone.current) return;
    initDone.current = true;

    // Detect WebGL support
    const testCanvas = document.createElement('canvas');
    const ctx = testCanvas.getContext('webgl2') || testCanvas.getContext('webgl');
    if (!ctx) { setWebglError(true); return; }

    // Size canvas to fill container before init
    const container = containerRef.current;
    const canvas = canvasRef.current;
    canvas.width  = container.clientWidth;
    canvas.height = container.clientHeight;

    try {
      gameInstance.onStateChange((state, s) => {
        setGameState(state);
        setStats({ ...s });
        if (state === 'gameover') setCanRevive((gameInstance as any).canRevive ?? true);
      });
      gameInstance.init(canvasRef.current);
    } catch (err) {
      console.error('Game init failed:', err);
      setWebglError(true);
      return;
    }

    const handleResize = () => {
      if (!containerRef.current) return;
      const { clientWidth: w, clientHeight: h } = containerRef.current;
      gameInstance.resize(w, h);
    };
    const ro = new ResizeObserver(handleResize);
    ro.observe(container);

    return () => {
      ro.disconnect();
      gameInstance.destroy();
      initDone.current = false;
    };
  }, []);

  const handlePause   = useCallback(() => gameInstance.pauseGame(), []);
  const handleResume  = useCallback(() => gameInstance.resumeGame(), []);
  const handleRestart = useCallback(() => { setCanRevive(true); gameInstance.startRun(); }, []);
  const handleMenu    = useCallback(() => gameInstance.goToMenu(), []);
  const handlePlay    = useCallback(() => gameInstance.startRun(), []);
  const handleRevive  = useCallback(() => gameInstance.revivePlayer(), []);

  return (
    <div ref={containerRef} className="relative w-full h-full bg-black overflow-hidden"
         style={{ touchAction: 'none' }}>
      {webglError ? (
        <div className="absolute inset-0 flex flex-col items-center justify-center bg-gray-900 text-white text-center p-8">
          <div className="text-6xl mb-4">⚠️</div>
          <h2 className="text-2xl font-bold mb-2 text-yellow-300">WebGL Not Available</h2>
          <p className="text-gray-400 max-w-sm">
            Street Dash requires WebGL for 3D graphics. Please open this page in a modern browser
            (Chrome, Firefox, Edge, Safari) with hardware acceleration enabled.
          </p>
        </div>
      ) : (
        <>
          <canvas
            ref={canvasRef}
            className="w-full h-full block"
            style={{ touchAction: 'none' }}
          />

          {/* Overlays */}
          {gameState === 'menu' && (
            <MainMenuOverlay highScore={stats.highScore} onPlay={handlePlay} />
          )}
          {gameState === 'playing' && (
            <HUD stats={stats} onPause={handlePause} />
          )}
          {gameState === 'paused' && (
            <>
              <HUD stats={stats} onPause={handleResume} />
              <PauseOverlay onResume={handleResume} onRestart={handleRestart} onMenu={handleMenu} />
            </>
          )}
          {gameState === 'gameover' && (
            <GameOverOverlay
              stats={stats}
              canRevive={canRevive}
              onRestart={handleRestart}
              onRevive={handleRevive}
              onMenu={handleMenu}
            />
          )}
        </>
      )}
    </div>
  );
}
