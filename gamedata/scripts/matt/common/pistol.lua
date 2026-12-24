-- Script pistol (OBJ) of the item COMMON in MATT.
-- Bolts of light: the shots of the pistol and the rapid fire (1, 2), the laser and the bolts of enemies (11, 18, 19,
-- 21). The game draws the bolt from the numbers here. It leaves the gun growing, flies, and shrinks where it hits.
-- script_short_b: length of the bolt in pieces of beam_step. script_short_c: length of the tail behind it.
-- script_short_d: 1 = has a tail, 2 = put out the glow, 4 = no more puffs. script_int_b: life time in frames.
-- script_int_a: not 0 = the muzzle was inside of a wall.
script("pistol", "OBJ", function(self, s)
    self:on_event(part.on_deflected, event.deflected)
    self.width = 250
    self.height = 50
    self.depth = 250
    -- One piece of the bolt is the way of one frame.
    self.beam_step_x = self.vel_x
    self.beam_step_y = self.vel_y
    self.beam_step_z = self.vel_z
    self:spawn_sibling(part.end_after_flight)
    self:on_event(part.on_hit, event.hit)
    self:on_event(part.on_touched_wall, event.touched_wall)
    s:set_script_name("main")
    -- Fired into a wall. A bolt of an enemy just goes; one of the player (kind 4) hits that wall.
    if self.script_int_a ~= 0 then
        if self.collision_kind ~= 4 then
            self:remove_self()
            return
        end
        self:spawn(part.hit_wall_at_muzzle)
        return
    end
    -- 4096: one test along the way; 128: moving platforms count too.
    self.collision_mask = 4224
    self.script_short_b = -1
    -- Comes out of the muzzle: grows to 5 pieces.
    while true do
        self.script_short_b = self.script_short_b + 1
        if self.script_short_b >= 5 then
            break
        end
        self:update_shot_trail()
        s:wait(1)
    end
    -- The tail grows during the flight. on_hit and the end of the life time stop this script by its name.
    while true do
        self:update_shot_trail()
        s:wait(1)
        self.script_short_c = self.script_short_c + 1
    end
end)

-- The muzzle is in a wall: half a step back and hit the wall from there.
function part.hit_wall_at_muzzle(self, s)
    self.collision_mask = 4224
    self.pos_x = self.pos_x - sar(self.beam_step_x, 1)
    self.pos_y = self.pos_y - sar(self.beam_step_y, 1)
    self.pos_z = self.pos_z - sar(self.beam_step_z, 1)
    s:wait(2)
    return s:jump(part.on_touched_wall)
end

-- It hit a player or an enemy that nothing can hurt: flies back the way it came, up to 300 aside on each axis,
-- for 10 frames, and hits nobody any more.
function part.on_deflected(self, s)
    s:stop_other_scripts()
    self:remove_all_triggers()
    game.create_emitter(1, self.pos_x, self.pos_y, self.pos_z, 16, 0)
    -- An error of 150 to 300 to one of the sides, the same for each axis.
    self.script_short_b = game.random(300) - 150
    if self.script_short_b >= 0 then
        self.script_short_b = self.script_short_b + 150
    else
        self.script_short_b = self.script_short_b - 150
    end
    self.vel_x = -self.beam_step_x + self.script_short_b
    self.script_short_b = game.random(300) - 150
    if self.script_short_b >= 0 then
        self.script_short_b = self.script_short_b + 150
    else
        self.script_short_b = self.script_short_b - 150
    end
    self.vel_y = -self.beam_step_y + self.script_short_b
    self.script_short_b = game.random(300) - 150
    if self.script_short_b >= 0 then
        self.script_short_b = self.script_short_b + 150
    else
        self.script_short_b = self.script_short_b - 150
    end
    self.vel_z = -self.beam_step_z + self.script_short_b
    self.script_short_b = 0
    self.script_short_c = 0
    self.script_int_b = 10
    self.collision_kind = 0
    -- Begins its flight anew with the new velocity.
    return s:jump(at("pistol"))
end

-- It hit a wall: explosion, then as below.
function part.on_touched_wall(self, s)
    self:remove_trigger(event.hit)
    s:set_script_name("hit")
    self:explode_shot()
    return s:jump(part.on_hit)
end

-- It hit somebody. 4096: a spent shot, which does no more damage.
function part.on_hit(self, s)
    self.collision_kind = 4096
    self:remove_trigger(event.touched_wall)
    self:stop_script("wait")
    return s:jump(part.shrink_and_end)
end

-- The end of the bolt: it gets shorter in each frame, first the bolt, then the tail.
function part.shrink_and_end(self, s)
    self:stop_script("main")
    if self.script_short_c ~= 0 then
        self.script_short_c = self.script_short_c - 1
    else
        self.script_short_b = self.script_short_b - 2
    end
    self.script_short_d = self.script_short_d | 6
    -- Each piece that goes from the bolt is added to the tail.
    while true do
        self.script_short_b = self.script_short_b - 1
        if self.script_short_b <= 0 then
            break
        end
        self.script_short_c = self.script_short_c + 1
        self:update_shot_trail()
        s:wait(1)
    end
    if self.script_short_d & 1 ~= 0 then
        while true do
            self.script_short_c = self.script_short_c - 1
            if self.script_short_c <= 0 then
                break
            end
            self:update_shot_trail()
            s:wait(1)
        end
    end
    self:remove_self()
end

-- Beside the flight: ends a bolt that met nothing.
function part.end_after_flight(self, s)
    s:set_script_name("wait")
    s:wait(self.script_int_b)
    return s:jump(part.shrink_and_end)
end
