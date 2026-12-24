-- Script DROPBLK (OBJ) of the item COMMON in DYLAN.
-- A block that shakes under the player and then falls, or shrinks to nothing. It comes back after a while.
script("DROPBLK", "OBJ", function(self, s)
    self:on_event(part.on_touched_ground, event.touched_ground)
    s:set_script_name("norm")
    self.scale_x = 0
    self.scale_y = 0
    self.scale_z = 0
    self:spawn(part.grow)
    -- Rocks a little until it is touched: rot_x between -48 and 16 (4096 = a full turn), once in 32 ticks.
    -- script_short_b: phase of the rocking.
    while true do
        self.rot_x = sar(i32(game.sine(self.script_short_b) - 2048), 7)
        self.script_short_b = self.script_short_b + 128
        s:wait(1)
    end
end)

-- The block appears: from nothing to full size (4096) in 8 ticks. script_short_a: steps left.
function part.grow(self, s)
    self.script_short_a = 8
    while true do
        self.script_short_a = self.script_short_a - 1
        if self.script_short_a == 0 then
            break
        end
        local scale = self.scale_z + 512
        self.scale_x = scale
        self.scale_y = scale
        self.scale_z = scale
        s:wait(1)
    end
    self.scale_x = 4096
    self.scale_y = 4096
    self.scale_z = 4096
end

-- Something is on the block, s[-1] says who. Only the player makes it fall.
function part.on_touched_ground(self, s)
    s:reserve(1)
    self:stop_script("norm")
    if game.player ~= s[-1] then
        self:on_event(part.on_touched_ground, event.touched_ground)
        return
    end
    self:stop_script("norm")
    s:wait(25)
    -- It trembles seven times. script_short_a: counter of all loops from here on.
    self.script_short_a = 7
    self.script_short_b = 0 -- from now on the speed of the fall
    self.flags = self.flags | 262144 -- 0x40000: who stands on it is not carried along
    self.rot_x = -32
    self:start_loop_sound(game.get_ambient_sound_bank(), 40, 2112)
    while true do
        local shakes_left = self.script_short_a
        self.script_short_a = self.script_short_a - 1
        if shakes_left == 0 then
            break
        end
        self.rot_x = self.rot_x + 64
        s:wait(2)
        self.rot_x = self.rot_x - 64
        s:wait(2)
    end
    self:stop_loop_sound(2112)
    self:set_respawn_delay(200)
    -- Byte 0 of the waypoints in the placement: 0 = it falls, else it shrinks.
    if self:get_waypoint_id(0) == 0 then
        self.no_object_collision = 1
        s:wait(1)
        -- Falls for a second, faster and faster, and turns over.
        self.script_short_a = 30
        while true do
            local ticks_left = self.script_short_a
            self.script_short_a = self.script_short_a - 1
            if ticks_left == 0 then
                break
            end
            self.pos_y = self.pos_y + self.script_short_b
            self.script_short_b = self.script_short_b + 100
            self.rot_x = self.rot_x + 256
            s:wait(1)
        end
    else
        self.no_object_collision = 1
        s:wait(1)
        -- Half as big in every tick.
        self.script_short_a = 15
        while true do
            local ticks_left = self.script_short_a
            self.script_short_a = self.script_short_a - 1
            if ticks_left == 0 then
                break
            end
            self.scale_x = idiv(self.scale_x, 2)
            self.scale_y = idiv(self.scale_y, 2)
            self.scale_z = idiv(self.scale_z, 2)
            s:wait(1)
        end
    end
    -- script_short_c: 1 when PDRPBLK started it, then the block does not come back.
    if self.script_short_c == 0 then
        self:remove_self_with_respawn(200)
    else
        self:remove_self_with_respawn(-1)
    end
end
