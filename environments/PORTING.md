# Porting a Beat Saber Environment

WiiSaber environments are self-contained Lua scripts. C++ only loads the scene,
Lua bridge, beatmap parser, and shared lighting helpers.

## Files

Put each environment on the SD card at:

```text
sd:/apps/wiisaber/Assets/environments/<Name>/<Name>.xml
sd:/apps/wiisaber/Assets/environments/<Name>/<Name>.lua
sd:/apps/wiisaber/Assets/environments/<Name>/<assets>
```

Environment files belong inside the repository's `Assets/` folder, which is
copied beside `wiisaber.dol`. Set the active environment in `src/app/main.cpp`:

```cpp
const Char *WiiSaber::kEnvironmentName = "DefaultEnvironment";
```

Keep exported scene node names stable. A Lua script should target the exact
names found in `<Name>.xml`.

## Lua callback API

Implement only the callbacks needed by the environment:

| Callback | Purpose |
| --- | --- |
| `on_bind()` | Find and cache scene nodes after scene import |
| `on_reset()` | Restore authored transforms and clear animation state |
| `on_color(lane, r, g, b, brightness)` | Handle a basic color event |
| `on_float(lane, value, next_value, seconds_until_next)` | Handle a Float FX event |
| `on_update(delta_seconds, elapsed_seconds)` | Advance continuous animation |

Register beatmap lane IDs near the top of the Lua script:

```lua
register_lane(0, 0)  -- basic color event
register_lane(8, 1)  -- Float FX event
```

The second argument is `0` for color and `1` for Float FX.

## Lua scene API

| Function | Purpose |
| --- | --- |
| `find_nodes(name)` | Find named scene nodes and return Lua handles |
| `find_child(name)` | Find a direct named child |
| `node_initial_z(handle)` | Read a node's authored Z position |
| `node_set_z(handle, z)` | Set a node's local Z position |
| `node_rotate_axis(handle, x, y, z, degrees)` | Compose a local axis rotation |
| `node_reset(handle)` | Restore a node's authored transform |
| `set_named_light(name, r, g, b)` | Color a named subtree; return matching-node and colorable-object counts |
| `set_effect_light(r, g, b, enabled)` | Set the environment fill light |
| `lua_log(text)` | Print diagnostic text |

Lua node handles are script-local integers returned by `find_nodes()` or
`find_child()`. Cache them in `on_bind()` instead of searching each frame.

## Example

```lua
ring_nodes = {}

register_lane(8, 1)

function on_bind()
    ring_nodes = find_nodes("SmallTrackLaneRing(Clone)")
end

function on_reset()
    for i = 1, #ring_nodes do
        node_reset(ring_nodes[i])
    end
end

function on_float(lane, value, next_value, seconds_until_next)
    if lane == 8 then
        ring_speed = value
    end
end

function on_update(delta)
    ring_angle = (ring_angle or 0) + (ring_speed or 0) * delta
    for i = 1, #ring_nodes do
        node_rotate_axis(ring_nodes[i], 0, 0, 1, ring_angle)
    end
end
```

## Color events

The lane argument is the beatmap file-format basic event type:

- V3: `_type` or `et`
- V4: `t` in `basicEventsData`

It is not a ChroMapper LightIntensityData ID or scene-node index. Chroma
`_lightID` / `lightID` values are separate and are not basic lane IDs.

Map an active lane to only the renderable light targets that belong to it.
Use `set_named_light()` for named targets; bind a parent transform only when
its renderable descendants are intended to be affected.

Basic event values use these groups:

- `0`: off
- `1`–`4`: environment color 0
- `5`–`8`: environment color 1
- `9`–`12`: white

The beatmap runner reads normal and boost palettes from `Info.dat`. If none are
declared, the Lua environment uses the shared fallback colors.

## Animation rules

- Cache nodes in `on_bind()`.
- Store authored transforms and restore them in `on_reset()`.
- Handle event state in `on_float()` or `on_color()`.
- Advance continuous motion in `on_update()`.
- Modify node `Local` transforms, not scene/world transforms.
- Call no C++ or scene searches from every frame when a cached handle is enough.
- Set `set_effect_light()` only when updating the shared fill light.

## Port checklist

1. Export `<Name>.xml` and all referenced assets.
2. Add `<Name>.lua` beside the scene.
3. Register required lane IDs.
4. Cache and verify named scene targets.
5. Implement color, Float FX, reset, and frame callbacks.
6. Test scene import and callback bindings through Dolphin OSReport logs.
