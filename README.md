# WiiSaber

Wii homebrew scene viewer built with devkitPPC, libogc, and the Wire3D
submodule. The active DefaultEnvironment scene and animation bindings are
currently selected directly in C++.

## Build

Initialize the Wire3D submodule after cloning:

```sh
git submodule update --init --recursive
source /etc/profile.d/devkit-env.sh
dkp-pacman -S ppc-libvorbisidec
make
```

The build produces `wiisaber.dol` in the project root.
The Wii Ogg player example and the Tremor decoder are used for music playback.

## Scene files

Place the DefaultEnvironment Wire3D export and its assets here:

```text
sd:/apps/wiisaber/Assets/environments/DefaultEnvironment/DefaultEnvironment.xml
sd:/apps/wiisaber/Assets/environments/DefaultEnvironment/DefaultEnvironment.lua
sd:/apps/wiisaber/Assets/environments/DefaultEnvironment/<mesh and texture assets>
```

The beatmap path, BPM, and camera are set in `src/app/main.cpp`. Environment
lane registrations and animation behavior live in
`Assets/environments/DefaultEnvironment/DefaultEnvironment.lua`. Reusable Lua
scene bridging and overdrive coloring are in `src/environment/`.

Music is loaded from the song filename in the selected map's `Info.dat`.
Beatmap event timing follows the Ogg playback clock when audio starts.

The DefaultEnvironment lighting handler defines its fallback light colors
there. When `Info.dat` declares environment colors, the runner uses those colors
for basic light events; maps without declared environment colors use the
environment defaults.

## Environment animation callbacks

Beatmap events are dispatched through the generic `LuaEnvironmentCallbacks`
in `src/environment/LuaEnvironment.cpp`. Lua scripts implement `on_bind()`,
`on_reset()`, `on_color()`, `on_float()`, and `on_update(delta, elapsed)`.
The beatmap parser dispatches events forward from beat zero without seeking.

DefaultEnvironment currently applies basic color lanes and boost palettes to
its named light meshes. Float FX and GLS callbacks are interface hooks; GLS
event groups are not yet parsed or dispatched, and Float FX lanes do not yet
animate the scene. See the [environment porting guide](environments/PORTING.md)
for the implementation steps and current support boundary.

## Camera controls

Use the Wii Remote D-pad to move forward/back and strafe, buttons **1/2** to
turn, and **A/B** to move up/down.

Wire3D is included as an LGPL-3.0 submodule. Its source and license are in
`third_party/Wire3D`.

## Source layout

```text
src/
  app/                         Wii application entry point and frame loop
  beatmap/                     Versioned event parsers and shared playback
  environment/                 Lua bridge, callbacks, and lighting helpers
    LightingUtils.cpp          shared overdrive coloring and light halos
    LuaEnvironment.cpp         generic Lua environment runtime
  environments/
    DefaultEnvironment/
      DefaultEnvironment.lua   environment lane and animation script
      DefaultEnvironment.xml   exported scene
```

Environment specific scene behavior belongs under its environment folder;
shared event interfaces and beatmap playback stay independent of any one
environment.

See [the environment porting guide](environments/PORTING.md) for scene
setup, callbacks, transforms, basic lighting, and GLS implementation notes.
