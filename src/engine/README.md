# engine/: the game's engine layer

Everything here sits between the N64 library (libultra) and the game itself:
starting the console up, the main loop, drawing frames, reading the
controllers, memory, loading data from the cartridge, maths, the camera,
particles and collision. The game code (`src/game`, `src/world`,
`src/combat`, the menus) is built on top of it.

## How a frame happens

1. **Start-up.** `MemCheck.cpp` measures the RAM (4 MB, or 8 MB with the
   Expansion Pak) and lays it out: depth buffer after the code, two frame
   buffers at the top, the heap in between. `Heap.cpp` turns the middle into
   the game's own malloc/free. `Gfx.cpp` (`Graphics::initGfx`) allocates the
   display lists and picks the video mode. `RomCopy.cpp`, `Controller.cpp`
   and `CrashThread.cpp` each start a small thread.
2. **The app thread** (`App.cpp`, `appProc`) waits for the scheduler:
   - on every *retrace* it starts a display list (`Graphics::StartGfxList`),
     lets the current app state draw into it (`appProc_caseSwitch`: title,
     game, Controller Pak screens, region check), closes it
     (`Graphics::EndList`), checks it fits, and sends it to the RSP
     (`Graphics::CreateTask`);
   - on *done* it counts the frame and checks whether the sun for the lens
     flare is hidden (a depth-buffer read);
   - on *pre-NMI* (reset button) it stops sound and video.
3. **Input** comes from the controller thread's ring buffer
   (`Controller::GetInput`), filled once per retrace.
4. **Data** (models, maps, databases) is copied from the cartridge with
   `RomCopy::Copy` (DMA, done by the RomCopy thread).

## Files

| File | What it does |
|---|---|
| `Boot.cpp` | The first code to run: `bootproc` starts the OS and the init thread; `InitProc` sets up memory, the PI manager, the scheduler and every system, then starts the app thread (their data in `gBoot`). |
| `App.cpp` | The app thread: the main loop described above. |
| `Controller.cpp` | Controller thread and input buffer; analog stick as -1..1 and as 4 extra "buttons"; held-button timers; wrappers for the Controller Pak (saves), Rumble Pak and Transfer Pak. |
| `Gfx.cpp` | `gGfxManager`: display lists, frame buffers, video modes (320x240, or 512x240 / 32-bit with the Expansion Pak), the RSP task, copying the last frame (pause background, save picture), debug rectangles/text and the debug system monitor. |
| `MemCheck.cpp` | RAM size and memory layout at start-up. |
| `Heap.cpp` | The heap: tagged blocks, a best-fit free list, `gMemMonitor` totals. `new`/`delete` and the `HALLOC`/`HFREE` macros use it. |
| `MemoryMaker.cpp` | Without the Expansion Pak: saves the party and quest state, frees the databases and strings before big scenes, reloads them afterwards. |
| `RomCopy.cpp` | DMA copies from the cartridge (8 request slots, a worker thread). |
| `CrashThread.cpp`, `crashInfo.cpp` | The crash thread and the crash screen (retail: version, thread, pc/ra, cause, last printed text). |
| `Math.cpp` | Vector (2D/3D/4D) and matrix helpers. |
| `Random.cpp` | The random number generator (a linear congruential generator). |
| `Particles.cpp` | The particle system: particle heads, up to 16 emitters with callbacks, textured squares. |
| `PlaneObj.cpp` | Flat textured squares in the 3D world (shadows, combat damage numbers). |
| `camera/Camera.cpp` | The game camera: position and aim sliding towards targets; follow, free, hold modes; wall avoidance. |
| `camera/CameraVoxel.cpp` | Camera voxels (map objects that take over the camera) and dialogue script cameras. |
| `collision/Collide.cpp` | Collision set-up helpers: collision spheres, grid sections. |
| `collision/Collide2.cpp` | The basic tests: point in triangle, sphere against triangle / edge / point. |
| `collision/MapCollision.cpp` | Collision against a map's grid of sections; `CheckCollision` (line of sight) and moving collision spheres each tick (`ProcessCollisionSphere`). |
| `collision/Physics.cpp` | Collision response: push out of walls and floors, bounce, friction, trigger callbacks. |
| `globals/*.cpp` | Global variables waiting for their real source file (not built). |

## Key structs (headers in `include/engine/`)

- `gfxManager` (`graphics.h`), the one instance `gGfxManager`: display lists,
  frame buffers, tasks, video mode, debug font. `Graphics` holds its
  functions (static members).
- `ContManageStruct` / `controllerBuffer` / `ControllerFull` (`Controller.h`):
  the controller manager, the per-port ring buffer and one input.
- `HeapBlock`, `MemMon_struct` (`heapN64.h`): heap block tags and totals.
- `RomcopyManageStruct` (`romcopy.h`): the copy thread's request slots.
- `Camera_struct`, `ScriptCamera_struct` (`camera/Camera.h`): the camera
  and the dialogue script cameras.
- `collisionSphere` (`collision/collide.h`): a moving hitbox; `CollideSection`
  (`include/borg/borg9/b9phys.h`): one grid cell of a map's collision shapes.
- The rest, one header per file: `mathN64.h` (vectors and matrices),
  `particle.h`, `PlaneObj.h`, `randClass.h`, `memcheck.h`, `memaker.h`,
  `crash.h`.

## Still parked (built from the ROM's own bytes; see STUCK.md)

| File | Functions | Why |
|---|---|---|
| `App.cpp` | `appProc` | register/saved-register choices (270 vs 268 words) |
| `Controller.cpp` | `Controller::proc` | the ROM keeps the message queue's address in a register and finds `gContManager` from it |
| `PlaneObj.cpp` | `PlaneObj_Render` | 593/603 words; U/V kept in saved registers in the ROM |
| `camera/Camera.cpp` | `Camera::CreateFocusFromMultiple` | same instructions; three float registers swapped |
| `camera/CameraVoxel.cpp` | `processVoxelCamera` | 4 lines, register choices |
| `collision/Physics.cpp` | `CollideCollisionSphereWithVoxelPolys` | register allocation across its big loop |

Everything else in this folder is matched C++ and builds into the
byte-identical ROM.

## globals/

Some global variables (`gMemMonitor`, `gExpPakFlag`, the crash screen's
cause table...) belong to these files, but our ROM build cannot place a
file's data section yet. Their definitions wait in `globals/` (not built),
and the files only declare them, until that is possible.
