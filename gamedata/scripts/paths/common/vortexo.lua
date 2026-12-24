-- Script VORTEXO (OBJ) of the item COMMON in PATHS.
-- The whirlwind on the roof of DES2CIT that carries Blasto into the city (made by the floor or wall VORTEXP). One long
-- scene: the whirlwind rises, he and the two pears (PEARFLL) are lifted up and shrink, CITY1 is loaded in place of
-- DES2CIT, and he grows again and falls into the city. The camera is VORTEXC.
script("VORTEXO", "OBJ", function(self, s)
    local _
    -- s[-3]: how far he is turned in this tick. s[-2]: his x, only written. s[-1]: 1 = his animation could be played.
    s:reserve(3)
    game.debug_print("VORTEX", " start")
    -- object_a: the player. He is put back to where he was before the last movement and held there.
    self.object_a = game.player
    self.object_a.pos_x = self.object_a.prev_pos_x
    self.object_a.pos_y = self.object_a.prev_pos_y
    self.object_a.pos_z = self.object_a.prev_pos_z
    local player = s:with(self.object_a)
    player:spawn(part.lockpl)
    _ = s:end_with()
    -- Sense 131072: this actor is not removed when it is far away.
    self:set_sense_flags(131072)
    -- Not held inside of the level, no controls, cannot be hurt.
    game.actors_ignore_push = 1
    game.controls_locked = 1
    game.level_ending = 1
    -- Set 10, number 3: his animation in the whirlwind, asked for in advance.
    _ = s:with(self.object_a)
    game.select_player_anim_set(10, 3)
    _ = s:end_with()
    self.object_a.move_speed = 0
    self.object_a.forward_speed = 0
    s:wait(1)
    player = s:with(self.object_a)
    player:set_anim(0)
    _ = s:end_with()
    s[-3] = -1
    -- vector_a: where he stands, vector_b: 4000 higher, the upper end of the whirlwind. The pears read vector_b too.
    self.vector_a_x = self.object_a.pos_x
    self.vector_a_y = self.object_a.pos_y
    self.vector_a_z = self.object_a.pos_z
    self.vector_b_x = self.object_a.pos_x
    self.vector_b_y = self.object_a.pos_y - 4000
    self.vector_b_z = self.object_a.pos_z
    -- The picture of the whirlwind after half a second, for 430 ticks; its roar; thunder; the call for the two pears.
    self:spawn_sibling(part.show_whirlwind, 15, 430)
    game.play_sound_with_volume("amvt", 0, -1)
    self:spawn_sibling(part.thunder)
    s:wait(15)
    self:spawn_sibling(part.call_pears, 0, 15)
    -- Turns him to the yaw 1600 (4096 = a full turn), by an eighth of what is left in each tick.
    while s[-3] ~= 0 do
        s[-3] = idiv(game.ring_difference(game.get_player_yaw(), 1600, 4096), 8)
        local yaw = game.get_player_yaw()
        game.set_player_yaw(yaw + s[-3])
        s:wait(1)
    end
    s:wait(15)
    game.debug_print("VORTEX", self.vector_a_x, self.vector_a_y, self.vector_a_z, self.vector_b_x, self.vector_b_y, self.vector_b_z)
    -- Now the animation begins; playovr also locks the set.
    _ = s:with(self.object_a)
    game.select_player_anim_set(10, 3)
    _ = s:end_with()
    _ = s:with(self.object_a)
    s:push(10, 3, 0)
    s:call(at("playovr"), 3)
    _ = s.subject
    _ = s:end_with()
    -- object_c: the old camera, object_b: the new one, which begins at the same place.
    self.object_c = game.camera
    player = s:with(self.object_a)
    local scene_camera = player:spawn_actor("", "VORTEXC")
    _ = s:end_with()
    self.object_b = scene_camera
    local camera = s:with(self.object_b)
    camera:copy_camera_transform()
    _ = s:end_with()
    camera = s:with(self.object_b)
    camera:set_sense_flags(131072)
    _ = s:end_with()
    game.debug_print("VORTEXXP", self.object_b.pos_x, self.object_b.pos_y, self.object_b.pos_z)
    game.debug_print("VORTEXXC", self.object_c.pos_x, self.object_c.pos_y, self.object_c.pos_z)
    -- What he says to it.
    game.play_event_line(200, game.get_player_yaw())
    self.object_a = game.player
    player = s:with(self.object_a)
    player:stop_script("lockpl")
    _ = s:end_with()
    -- Four seconds (120 ticks) up; script_short_a counts the ticks.
    self.script_short_a = 0
    while true do
        local still_rising = b2i(self.script_short_a < 120)
        self.script_short_a = self.script_short_a + 1
        if still_rising == 0 then
            break
        end
        self.object_a.pos_x, self.object_a.pos_y, self.object_a.pos_z = game.interpolate_vector(self.vector_a_x, self.vector_a_y, self.vector_a_z, self.vector_b_x, self.vector_b_y, self.vector_b_z, self.script_short_a, 120)
        s:wait(1)
    end
    s:wait(1)
    if self.object_a.anim_id ~= 3 then
        s[-1] = 0
    else
        s[-1] = 1
    end
    -- Level 12 is CITY1, 48 is DES2CIT; loaded without a loading screen.
    game.level_to_unload = 48
    game.seamless_level_change = 1
    game.level_change_ready = 0
    game.next_level = 12
    s:wait(12)
    s[-2] = self.object_a.pos_x
    -- script_short_b: 1 = the places below are those of the new level.
    -- He hangs at the upper end and shrinks to nothing in four seconds; script_short_a counts down.
    self.script_short_b = 0
    self.script_short_a = 120
    while true do
        local ticks_left = self.script_short_a
        self.script_short_a = self.script_short_a - 1
        if ticks_left == 0 then
            break
        end
        -- The change of the level has put him somewhere else: the camera is moved by as much, and from now on both
        -- ends of his way are the new place.
        if game.level_change_ready ~= 0 and self.script_short_b == 0 then
            self.object_b.pos_x = self.object_b.pos_x - (self.vector_b_x - self.object_a.pos_x)
            self.object_b.pos_y = self.object_b.pos_y - (self.vector_b_y - self.object_a.pos_y)
            self.object_b.pos_z = self.object_b.pos_z - (self.vector_b_z - self.object_a.pos_z)
            local new_x = self.object_a.pos_x
            self.vector_a_x = new_x
            self.vector_b_x = new_x
            local new_y = self.object_a.pos_y
            self.vector_a_y = new_y
            self.vector_b_y = new_y
            local new_z = self.object_a.pos_z
            self.vector_a_z = new_z
            self.vector_b_z = new_z
            self.script_short_b = 1
        end
        -- Step 120 of 120: always the upper end.
        self.object_a.pos_x, self.object_a.pos_y, self.object_a.pos_z = game.interpolate_vector(self.vector_a_x, self.vector_a_y, self.vector_a_z, self.vector_b_x, self.vector_b_y, self.vector_b_z, 120, 120)
        local scale = idiv(4096 * self.script_short_a, 120)
        self.object_a.scale_x = scale
        self.object_a.scale_y = scale
        self.object_a.scale_z = scale
        s[-2] = self.object_a.pos_x
        s:wait(1)
    end
    -- In the city: the whirlwind becomes quiet, and he grows to his size again in four seconds.
    game.fade_sound_volume("amvt", 0, 0, 115, 2)
    self:stop_script("thund")
    self.script_short_a = 0
    while true do
        local still_growing = b2i(self.script_short_a < 120)
        self.script_short_a = self.script_short_a + 1
        if still_growing == 0 then
            break
        end
        self.object_a.pos_x, self.object_a.pos_y, self.object_a.pos_z = game.interpolate_vector(self.vector_a_x, self.vector_a_y, self.vector_a_z, self.vector_b_x, self.vector_b_y, self.vector_b_z, 120, 120)
        local scale = idiv(4096 * self.script_short_a, 120)
        self.object_a.scale_x = scale
        self.object_a.scale_y = scale
        self.object_a.scale_z = scale
        s:wait(1)
    end
    game.stop_sound("amvt", 0)
    -- 4096 = scale 1.0.
    self.object_a.scale_x = 4096
    self.object_a.scale_y = 4096
    self.object_a.scale_z = 4096
    -- Back to his basic animations.
    _ = s:with(self.object_a)
    s:push(0, 0, 0)
    s:call(at("playovr"), 3)
    _ = s.subject
    _ = s:end_with()
    if s[-1] ~= 0 then
        _ = s:with(self.object_a)
        game.unlock_player_anim_set(10)
        _ = s:end_with()
    end
    camera = s:with(self.object_b)
    camera:remove_self()
    _ = s:end_with()
    game.debug_print("VORTEX", " end")
    game.stop_all_sound_voices()
    game.load_level_sounds("CITY1")
    game.start_music(0)
    game.controls_locked = 0
    -- He falls. Until ten seconds are over and he stands on something (contact flag 1024), nothing can hurt him.
    s:wait(300)
    while self.object_a.contact_flags & 1024 == 0 do
        s:wait(2)
    end
    game.level_ending = 0
    game.actors_ignore_push = 0
end)

-- "Lock player": runs on the player and holds him at his place until the script "lockpl" is stopped.
function part.lockpl(self, s)
    -- s[-3], s[-2], s[-1]: x, y, z of the place.
    s:reserve(3)
    s:set_script_name("lockpl")
    s[-3] = self.pos_x
    s[-2] = self.pos_y
    s[-1] = self.pos_z
    while true do
        self.forward_speed = 0
        self.vel_x = 0
        self.vel_y = 0
        self.vel_z = 0
        self.pos_x = s[-3]
        self.pos_y = s[-2]
        self.pos_z = s[-1]
        s:wait(1)
    end
end

-- Thunder and lightning every 1 to 4 seconds, each time a little deeper or softer, until "thund" is stopped.
function part.thunder(self, s)
    local _
    -- s[-2]: the usual pitch, s[-1]: the usual volume of the thunder (sound 1 of the bank "amvt").
    s:reserve(2)
    s[-2] = game.get_sound_pitch("amvt", 1, -1)
    s[-1] = game.get_sound_volume("amvt", 1, -1)
    s:wait(game.random(60) + 30)
    s:set_script_name("thund")
    while true do
        local usual_pitch = s[-2]
        game.slide_sound_pitch("amvt", 1, usual_pitch - game.random(8), 0, 2)
        -- The screen flashes almost white for 3 ticks.
        local world = s:with(game)
        world:spawn("scrflsh", 3, 230, 230, 250, 1)
        _ = s:end_with()
        local usual_volume = s[-1]
        game.play_sound_with_volume("amvt", 1, usual_volume - game.random(20))
        s:wait(game.random(80) + 30)
    end
end

-- Calls the two pears on the roof (PEARFLL): the shared values VORTEX 0 and 1 get this actor, one after the other.
-- s[-3]: ticks before the first, s[-2]: ticks from there to the second.
function part.call_pears(self, s)
    -- s[-1]: the old value, not used.
    s:reserve(3)
    s:wait(s[-3])
    local found
    found, s[-1] = self:get_shared_value("VORTEX", 0)
    if found ~= 0 then
        self:set_shared_value("VORTEX", 0, self:get_self())
    else
        self:create_shared_value("VORTEX", 0, self:get_self())
    end
    s:wait(s[-2])
    found, s[-1] = self:get_shared_value("VORTEX", 1)
    if found ~= 0 then
        self:set_shared_value("VORTEX", 1, self:get_self())
    else
        self:create_shared_value("VORTEX", 1, self:get_self())
    end
end

-- Shows the picture of the whirlwind over the whole screen. s[-2]: ticks before it, s[-1]: how many ticks.
function part.show_whirlwind(self, s)
    local _
    s:reserve(2)
    s:wait(s[-2])
    local duration = s[-1]
    local world = s:with(game)
    world:spawn("vortex", duration)
    _ = s:end_with()
end
