-- Script rpdfire (OBJ) of the item COMMON in MATT.
-- A bolt of light, simpler than the script pistol. By its name it is the shot of the rapid fire, but the table of the
-- weapons starts pistol for that one: no weapon uses this script.
-- script_short_a: frames flown. script_short_b: length of the bolt in pieces of beam_step.
script("rpdfire", "OBJ", function(self, s)
    self.width = 300
    self.height = 300
    self.depth = 300
    self.no_object_collision = 1
    self.drag_x = 4096
    self.drag_y = 4096
    self.drag_z = 4096
    self.gravity = 0
    -- One piece of the bolt is the way of one frame.
    self.beam_step_x = self.vel_x
    self.beam_step_y = self.vel_y
    self.beam_step_z = self.vel_z
    self:on_event(part.on_hit, event.hit)
    self:on_event(part.on_touched_wall, event.touched_wall)
    s:set_script_name("main")
    -- 4096: one test along the way; 128: moving platforms count too.
    self.collision_mask = 4224
    s:wait(1)
    self.script_short_b = 1
    self:update_shot_trail()
    s:wait(1)
    self.script_short_b = 5
    -- Flies for 40 frames.
    while true do
        local still_flying = b2i(self.script_short_a < 40)
        self.script_short_a = self.script_short_a + 1
        if still_flying == 0 then
            return s:jump(part.vanish)
        end
        self:update_shot_trail()
        s:wait(1)
    end
end)

-- The end of every way.
function part.vanish(self, s)
    self:remove_self()
end

-- It hit a wall: explosion.
function part.on_touched_wall(self, s)
    self:explode_shot()
    return s:jump(part.on_hit)
end

-- It hit somebody.
function part.on_hit(self, s)
    self:stop_script("main")
    self:remove_trigger(event.hit)
    self:remove_trigger(event.touched_wall)
    return s:jump(part.vanish)
end
