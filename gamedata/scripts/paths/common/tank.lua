-- Script TANK (OBJ) of the item COMMON in PATHS.
-- An alien in a tank (CITY1, SPIRE1). Weak shots bounce off. It drives and shoots like the enemies on foot, and it
-- tilts its gun for a shot and lets it back after it.
script("TANK", "OBJ", function(self, s)
    -- The bone of the gun. Bones can have a name of four letters instead of a number, this is "oint".
    self.look_bone = 1953393007
    -- Flag 1024: it has a sound of its own when it is hit.
    self.flags = self.flags | 1024
    self:hold_texture("eyeboss")
    -- Bit 1 of script_int_d: it stands on a platform. Until that is there it waits unseen in the air at its place.
    if self.script_int_d & 1 ~= 0 then
        self:apply_character_defaults()
        self.hidden = 1
        -- Floors (2) and polygons of other models (128).
        self.collision_mask = self.collision_mask | 130
        s:hold(self.sense_flags)
        s:hold(self.gravity)
        while self.ground_actor == 0 do
            self.pos_x = self.home_pos_x
            self.pos_y = self.home_pos_y
            self.pos_z = self.home_pos_z
            s:wait(1)
        end
        -- object_a: the platform; it begins in its middle.
        self.object_a = self.ground_actor
        self.pos_x = self.object_a.pos_x
        self.pos_y = self.object_a.pos_y
        self.pos_z = self.object_a.pos_z
        self.gravity = s:take()
        self.sense_flags = s:take()
        self.hidden = 0
    end
    s:call(at("setupAI"))
    -- Walls (1), floors (2), actors (4).
    self.collision_mask = 7
    self.collision_interval = 0
    -- Senses: sight 1, near 2, floor 8, turning 16, animation 65536; below 262144: does not leave its floor.
    self:replace_sense_flags(65563)
    -- reflect: weak shots bounce off.
    self:spawn("reflect")
    self:on_event(part.on_killed, event.killed)
    self:set_sense_flags(262144)
    self:on_event(part.spray_splinters, event.script_40, 1)
    self:on_event(at("DoChase"), event.player_near, 1)
    self:on_event(at("DoChase"), event.sees_player, 1)
    self:on_event(at("hear"), event.message_received, 1)
    self:spawn_sibling(at("DoIdle"))
    -- The noise of the engine: sound 31 of the bank "en04"; 666 is the number of the loop.
    self:spawn("SLINKO", 875589221, 31, 666)
    self:spawn(part.watch_gun)
end)

-- Runs all the time: starts part.tiltcan each time the tank takes aim (animations 5 and 6).
function part.watch_gun(self, s)
    while true do
        while self.anim_id ~= 5 and self.anim_id ~= 6 do
            s:wait(1)
        end
        self:spawn(part.tiltcan)
        while self.anim_id == 5 or self.anim_id == 6 do
            s:wait(1)
        end
        s:wait(1)
    end
end

-- Tilts the gun by 400 (about 35 degrees), waits for the shot (animations 12 and 13) and its end, then back again
-- at half the speed.
function part.tiltcan(self, s)
    self:stop_script("tiltcan")
    s:set_script_name("tiltcan")
    while self.look_rot_x < 400 do
        self.look_rot_x = self.look_rot_x + 40
        s:wait(1)
    end
    while self.anim_id ~= 12 and self.anim_id ~= 13 do
        s:wait(1)
    end
    while self.anim_id == 12 or self.anim_id == 13 do
        s:wait(1)
    end
    while self.look_rot_x > 0 do
        self.look_rot_x = self.look_rot_x - 20
        s:wait(1)
    end
end

-- A strong shot went through (raised by hit2): purple splinters at the place s[-3], s[-2], s[-1] = x, y, z.
function part.spray_splinters(self, s)
    s:reserve(3)
    game.set_emitter_color(game.create_emitter(8, s[-3], s[-2], s[-1], 16, 50), 160, 0, 160)
end

-- Death 22: it blows up.
function part.on_killed(self, s)
    self:spawn("death", 22)
end
