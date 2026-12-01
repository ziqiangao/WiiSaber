---@meta

---@alias WiiSaberLaneKind
---| 0 # ANIMATION_LANE_COLOUR
---| 1 # ANIMATION_LANE_FLOAT_FX

---@alias WiiSaberNodeHandle integer

---Register a beatmap lane with the Lua environment.
---@param lane integer Beat Saber basic event type ID
---@param kind WiiSaberLaneKind 0 for color, 1 for Float FX
function register_lane(lane, kind) end

---Find all scene nodes matching an exported node name.
---@param name string
---@return WiiSaberNodeHandle[]
function find_nodes(name) end

---Find a named direct scene child.
---@param name string
---@return WiiSaberNodeHandle
function find_child(name) end

---Read a cached node's authored Z position.
---@param handle WiiSaberNodeHandle
---@return number
function node_initial_z(handle) end

---Set a cached node's local Z position.
---@param handle WiiSaberNodeHandle
---@param z number
function node_set_z(handle, z) end

---Compose a rotation over a cached node's authored rotation.
---@param handle WiiSaberNodeHandle
---@param x number Axis X
---@param y number Axis Y
---@param z number Axis Z
---@param degrees number
function node_rotate_axis(handle, x, y, z, degrees) end

---Restore a cached node's authored transform.
---@param handle WiiSaberNodeHandle
function node_reset(handle) end

---Apply an RGB color to every renderable object below named scene targets.
---@param name string
---@param r number
---@param g number
---@param b number
---@return integer matchedNodes
---@return integer colorableObjects
function set_named_light(name, r, g, b) end

---Set the environment fill light.
---@param r number
---@param g number
---@param b number
---@param enabled boolean
function set_effect_light(r, g, b, enabled) end

---Write a diagnostic message to OSReport.
---@param text string
function lua_log(text) end

---Called once after the scene is bound.
function on_bind() end

---Called before playback to restore authored state.
function on_reset() end

---Called for a basic color event.
---@param lane integer Basic event type ID
---@param r number
---@param g number
---@param b number
---@param brightness number
function on_color(lane, r, g, b, brightness) end

---Called for a Float FX event.
---@param lane integer Basic event type ID
---@param value number
---@param next_value integer
---@param seconds_until_next number
function on_float(lane, value, next_value, seconds_until_next) end

---Called once per frame.
---@param delta_seconds number Capped frame delta
---@param elapsed_seconds number Total elapsed seconds
function on_update(delta_seconds, elapsed_seconds) end
