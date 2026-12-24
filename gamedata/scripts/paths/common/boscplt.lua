-- Script BOSCPLT (OBJ) of the item COMMON in PATHS.
-- The platform under Bosc in the last scene (FORT5, model BIBI2). The camera script of the scene knows it as actor
-- 11 and makes it shake and then sink, Bosc with it.
-- From the placement: script_int_a how far it tilts, script_int_b ticks between two shakes, script_int_c ticks it
-- sinks, script_int_d how far it sinks in a tick. The script then sets all four itself.
script("BOSCPLT", "OBJ", function(self, s)
    self.collision_kind = 0
    self.clip_top_y = -10000 -- what is more than 200 below its place is not drawn
    self.clip_bottom_y = self.pos_y + 200
    game.set_cutscene_actor(11, self:get_self())
    self:on_event(part.shake, event.deflected)
    self:on_event(part.sink, event.script_31)
    self.script_int_a = 40
    self.script_int_b = 3
    self.script_int_c = 40
    self.script_int_d = 30
end)

-- Sent by the scene: shakes from side to side until the platform sinks. object_a: Bosc, who shakes with it.
function part.shake(self, s)
    self:stop_script("control")
    s:set_script_name("control")
    self.object_a = game.find_actor_by_model("BOSCDIE")
    game.debug_print("Shake!!")
    while true do
        self.rot_z = self.rot_z + self.script_int_a
        if self.object_a ~= 0 then
            self.object_a.rot_z = self.object_a.rot_z + self.script_int_a
        end
        s:wait(self.script_int_b)
        self.rot_z = self.rot_z - self.script_int_a
        if self.object_a ~= 0 then
            self.object_a.rot_z = self.object_a.rot_z - self.script_int_a
        end
        s:wait(self.script_int_b)
    end
end

-- Sent by the scene: ends the shaking and sinks with Bosc, who is invisible afterwards.
-- script_short_a: ticks left.
function part.sink(self, s)
    local ticks_left
    self:stop_script("control")
    s:set_script_name("control")
    self.script_short_a = self.script_int_c
    while true do
        ticks_left = self.script_short_a
        self.script_short_a = self.script_short_a - 1
        if ticks_left == 0 then
            break
        end
        self.pos_y = self.pos_y + self.script_int_d -- y grows downwards
        if self.object_a ~= 0 then
            self.object_a.pos_y = self.object_a.pos_y + self.script_int_d
        end
        s:wait(1)
    end
    if self.object_a ~= 0 then
        self.object_a.hidden = 1
    end
end
