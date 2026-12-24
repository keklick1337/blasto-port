-- Script phlegm (OBJ) of the item ZMAIN in PATHS.
-- The slime that the swamp boss spits (shot 10): flies level for a second and explodes on the player.
-- script_int_b: how many frames it lives. object_c: what it hit.
script("phlegm", "OBJ", function(self, s)
    self.vel_y = 0
    self.script_int_b = 30
    self.no_object_collision = 1
    self.width = 300
    self.height = 200
    self.depth = 300
    -- 4096 = 1.0: no speed is lost.
    self.drag_x = 4096
    self.drag_y = 4096
    self.drag_z = 4096
    self.gravity = 0
    -- 8: shot of an enemy.
    self.collision_kind = 8
    -- Loop sound 15 of the bank "bl01" (825257058), under the number 666.
    self:spawn("SLINKO", 825257058, 15, 666)
    self:spawn_sibling(part.time_out)
    self:on_event(part.on_hit, event.hit)
    s:wait(1)
    s:set_script_name("main")
    self.collision_mask = 4
    while true do
        self:update_shot_trail()
        s:wait(1)
    end
end)

-- Touched something, s[-1]: bursts on the player, on his shots and on what is gone already, else flies on.
function part.on_hit(self, s)
    s:reserve(1)
    self.object_c = s[-1]
    -- 0x1005: player (1), shot of the player (4), 0x1000.
    if self.object_c == 0 or self.object_c.collision_kind & 4101 ~= 0 then
        self:spawn(part.burst)
        return
    end
    self:on_event(part.on_hit, event.hit)
end

-- A flash and sparks, and it is gone. The damage comes from the touch itself, not from here.
function part.burst(self, s)
    s:set_script_name("hit")
    self:remove_trigger(event.hit)
    self:remove_trigger(event.touched_wall)
    self:explode_shot()
    self:stop_script("wait")
    return s:jump(part.vanish)
end

-- The end of burst and of time_out: takes the shot away.
function part.vanish(self, s)
    self:stop_script("main")
    self:stop_script("pixel")
    self:remove_self()
end

-- It hit nothing during its life: gone without an explosion.
function part.time_out(self, s)
    s:set_script_name("wait")
    s:wait(self.script_int_b)
    return s:jump(part.vanish)
end
