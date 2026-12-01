----@diagnostic disable: lowercase-global

register_lane(0, 0)
register_lane(1, 0)
register_lane(2, 0)
register_lane(3, 0)
register_lane(4, 0)
register_lane(8, 1)
register_lane(9, 1)
register_lane(12, 1)
register_lane(13, 1)

lane_targets = {
    [0] = {
        "DoubleColorLaserL", "DoubleColorLaserL (1)", "DoubleColorLaserL (2)",
        "DoubleColorLaserL (3)", "DoubleColorLaserL (4)",
        "DoubleColorLaserR", "DoubleColorLaserR (1)", "DoubleColorLaserR (2)",
        "DoubleColorLaserR (3)", "DoubleColorLaserR (4)"
    },
    [1] = {
        "NeonTubeBothSidesDirectional", "NeonTubeBothSidesDirectional (1)",
        "NeonTubeBothSidesDirectional (2)", "NeonTubeBothSidesDirectional (3)"
    },
    [2] = {"BaseL", "NearBuildingLeft (1)", "NearBuildingLeft (2)", "NeonTubeL"},
    [3] = {"BaseR", "NearBuildingRight (1)", "NearBuildingRight (2)", "NeonTubeR"},
    [4] = {
        "FrontLights", "BackColumnNeon",
        "DoubleColorLaserL", "DoubleColorLaserL (1)", "DoubleColorLaserL (2)",
        "DoubleColorLaserL (3)", "DoubleColorLaserL (4)",
        "DoubleColorLaserR", "DoubleColorLaserR (1)", "DoubleColorLaserR (2)",
        "DoubleColorLaserR (3)", "DoubleColorLaserR (4)"
    }
}

lane_colors = {}
lane_brightness = {}
color_value_logged = {}
light_binding_logged = {}
ring_handles = {}
small_ring_offset = 0
ring_rotation = {}
ring_target = {}
ring_delay = {}
ring_zoom = {}
ring_zoom_target = {}
ring_elapsed = 0
ring_direction = 1
zoom_event_index = 0
left_handles = {}
right_handles = {}
left_angles = {}
right_angles = {}
left_speeds = {}
right_speeds = {}
left_wrapper = 0
right_wrapper = 0
left_wrapper_angle = 0
right_wrapper_angle = 0
left_wrapper_speed = 0
right_wrapper_speed = 0

local function sort_by_z(nodes)
    table.sort(nodes, function(a, b)
        return node_initial_z(a) < node_initial_z(b)
    end)
end

function on_bind()
    local small_rings = find_nodes("SmallTrackLaneRing(Clone)")
    local big_rings = find_nodes("BigTrackLaneRing(Clone)")
    sort_by_z(small_rings)
    sort_by_z(big_rings)
    ring_handles = {}
    for i = 1, #small_rings do ring_handles[#ring_handles + 1] = small_rings[i] end
    small_ring_offset = #ring_handles
    for i = 1, #big_rings do ring_handles[#ring_handles + 1] = big_rings[i] end
    left_handles = find_nodes("BaseL")
    right_handles = find_nodes("BaseR")
    left_wrapper = find_child("LightWrapper0")
    right_wrapper = find_child("LightWrapper1")
end

function on_reset()
    for lane = 0, 19 do
        lane_colors[lane] = {0, 0, 0}
        lane_brightness[lane] = 0
    end
    ring_elapsed = 0
    ring_direction = 1
    zoom_event_index = 0
    for i = 1, #ring_handles do
        local small = i <= small_ring_offset
        local ring_index = small and i - 1 or i - small_ring_offset - 1
        local angle = small and (45 + ring_index * 5) or 45
        ring_rotation[i] = angle
        ring_target[i] = angle
        ring_delay[i] = 0
        ring_zoom[i] = node_initial_z(ring_handles[i])
        ring_zoom_target[i] = ring_zoom[i]
        node_reset(ring_handles[i])
        node_rotate_axis(ring_handles[i], 0, 0, 1, angle)
    end
    for i = 1, #left_handles do
        left_angles[i] = 0
        left_speeds[i] = 0
        node_reset(left_handles[i])
    end
    for i = 1, #right_handles do
        right_angles[i] = 0
        right_speeds[i] = 0
        node_reset(right_handles[i])
    end
    if left_wrapper ~= 0 then node_reset(left_wrapper) end
    if right_wrapper ~= 0 then node_reset(right_wrapper) end
    left_wrapper_angle, right_wrapper_angle = 0, 0
    left_wrapper_speed, right_wrapper_speed = 0, 0
    set_effect_light(0, 0, 0, false)
end

function on_color(lane, red, green, blue, brightness)
    lane_colors[lane] = {red, green, blue}
    if not color_value_logged[lane] and red + green + blue > 0.01 and brightness > 0 then
        lua_log(string.format("color event lane=%d rgb=(%.2f,%.2f,%.2f) brightness=%.2f",
            lane, red, green, blue, brightness))
        color_value_logged[lane] = true
    end
    if red + green + blue > 0.01 then
        lane_brightness[lane] = brightness
    else
        lane_brightness[lane] = 0
    end
    local targets = lane_targets[lane]
    if targets then
        for i = 1, #targets do
            local target = targets[i]
            local matched, changed = set_named_light(target,
                red * brightness, green * brightness, blue * brightness)
            if not light_binding_logged[target] then
                lua_log(string.format("light target '%s': nodes=%d, colorable=%d",
                    target, matched, changed))
                light_binding_logged[target] = true
            end
        end
    end
    local r, g, b, weight = 0, 0, 0, 0
    for i = 0, 19 do
        local w = lane_brightness[i] or 0
        if w > 0 then
            local color = lane_colors[i] or {0, 0, 0}
            r = r + color[1] * w
            g = g + color[2] * w
            b = b + color[3] * w
            weight = weight + w
        end
    end
    if weight > 0 then
        r = r / weight * 1.6
        g = g / weight * 1.6
        b = b / weight * 1.6
        if r > 1 then r = 1 end
        if g > 1 then g = 1 end
        if b > 1 then b = 1 end
        set_effect_light(r, g, b, true)
    else
        set_effect_light(0, 0, 0, false)
    end
end

local function laser_pair_start(index)
    return (37 + (index - 1) * 97) % 360
end

function on_float(lane, value, next_value, seconds_until_next)
    if lane == 8 then
        ring_direction = ring_direction == 1 and -1 or 1
        ring_elapsed = 0
        local first = (ring_target[1] or 45) + ring_direction * 90
        for i = 1, #ring_handles do
            local small = i <= small_ring_offset
            local ring_index = small and i - 1 or i - small_ring_offset - 1
            ring_target[i] = first + ring_index * (small and 10 or 5) * ring_direction
            ring_delay[i] = ring_index * 0.02
        end
    elseif lane == 9 and value >= 0 then
        zoom_event_index = zoom_event_index + 1
        local step = (zoom_event_index % 2 == 1) and 1 or 3.5
        for i = 1, #ring_handles do
            local ring_index = i <= small_ring_offset and i - 1 or i - small_ring_offset - 1
            ring_zoom_target[i] = node_initial_z(ring_handles[i]) + ring_index * step
        end
    elseif lane == 12 then
        if value == 0 then
            for i = 1, #left_handles do left_speeds[i] = 0; left_angles[i] = 0 end
            left_wrapper_speed = 0
            left_wrapper_angle = 0
        else
            for i = 1, #left_handles do
                local direction = (i % 2 == 0) and -1 or 1
                left_angles[i] = laser_pair_start(i)
                left_speeds[i] = value * 20 * direction
            end
            left_wrapper_angle = 0
            left_wrapper_speed = -value * 40
        end
    elseif lane == 13 then
        if value == 0 then
            for i = 1, #right_handles do right_speeds[i] = 0; right_angles[i] = 0 end
            right_wrapper_speed = 0
            right_wrapper_angle = 0
        else
            for i = 1, #right_handles do
                local direction = (i % 2 == 0) and -1 or 1
                right_angles[i] = -laser_pair_start(i)
                right_speeds[i] = -value * 20 * direction
            end
            right_wrapper_angle = 0
            right_wrapper_speed = value * 40
        end
    end
end

function on_update(delta)
    if delta < 0 then delta = 0 end
    local zoom_blend = 1 - math.pow(2, -5 * delta)
    ring_elapsed = ring_elapsed + delta
    for i = 1, #ring_handles do
        if ring_elapsed >= (ring_delay[i] or 0) then
            local small = i <= small_ring_offset
            local speed = small and 4 or 2
            local tick_blend = 0.02 * speed
            local ring_blend = tick_blend >= 1 and 1 or
                1 - math.pow(1 - tick_blend, delta / 0.02)
            ring_rotation[i] = ring_rotation[i] + (ring_target[i] - ring_rotation[i]) * ring_blend
        end
        ring_zoom[i] = ring_zoom[i] + (ring_zoom_target[i] - ring_zoom[i]) * zoom_blend
        node_rotate_axis(ring_handles[i], 0, 0, 1, ring_rotation[i])
        node_set_z(ring_handles[i], ring_zoom[i])
    end
    for i = 1, #left_handles do
        left_angles[i] = left_angles[i] + left_speeds[i] * delta
        node_rotate_axis(left_handles[i], 0, 1, 0, left_angles[i])
    end
    for i = 1, #right_handles do
        right_angles[i] = right_angles[i] + right_speeds[i] * delta
        node_rotate_axis(right_handles[i], 0, 1, 0, right_angles[i])
    end
    left_wrapper_angle = left_wrapper_angle + left_wrapper_speed * delta
    right_wrapper_angle = right_wrapper_angle + right_wrapper_speed * delta
    if left_wrapper ~= 0 then
        node_rotate_axis(left_wrapper, -0.5565387, -0.24192187, -0.79481965, left_wrapper_angle)
    end
    if right_wrapper ~= 0 then
        node_rotate_axis(right_wrapper, 0.5565387, -0.24192187, -0.79481965, right_wrapper_angle)
    end
end
