-- Script KFCMAIN (OBJ) of the item KFCMAIN in PATHS.
-- The big bird of the desert that Blasto rides (item KFC); the sheik of AKFC sits on one too. It has two states:
-- it stands about and can be mounted (stand_idle), or it goes where its rider goes (carry_rider).
-- creator: the rider it was made for, 0 = none, the player can mount it. script_short_a: 1 waiting, 100 ridden.
-- script_int_a: number of a level flag from the placement, 0 = none. object_b: the player.
script("KFCMAIN", "OBJ", function(self, s)
    self:apply_character_defaults()
    -- 0x1000000: no water here.
    self.water_y = 16777216
    self:attach_shadow()
    -- 0x80: something the player can take, as the babes.
    self.collision_kind = 128
    self.collision_mask = 130
    -- 0x40018: floor below (8), turns to its target (0x10), is kept on land (0x40000).
    self:replace_sense_flags(262168)
    self:on_event(part.on_killed, event.killed)
    self:on_event(part.clear_own_level_flag, event.removed)
    self:on_event(part.on_hit, event.hit)
    self:on_event(part.run_away, event.jetpack_refueled)
    self:on_event(part.unload_ride_anims, event.removed)
    if self.creator ~= 0 then
        game.debug_print("kfcride")
        self:spawn_sibling(part.carry_rider)
    else
        game.debug_print("kfcidle")
        -- 0x20000: a nuke does nothing to it.
        self.flags = self.flags | 131072
        self:spawn_sibling(part.stand_idle)
        self:on_event(part.load_ride_anims, event.player_in_reach)
    end
    -- Models of the eggs it drops and of the chickens in them.
    self:on_event(part.keep_egg_model, event.model_loaded)
    self:request_model("KFCEGG", 1)
end)

-- The model of the egg is there: a hidden actor on the bird keeps it loaded. Then the model of the chicken.
function part.keep_egg_model(self, s)
    local kept_object = self.object_a
    -- 6776677 = the letters "egg"; the argument has no effect.
    self.object_a = self:spawn_attached_actor("KFCEGG", "", 6776677)
    self.object_a.hidden = 1
    self.object_a = kept_object
    self:on_event(part.keep_chicken_model, event.model_loaded)
    self:request_model("CHICKEN", 0)
end

-- The same for the model of the chicken (7040889 = "yok").
function part.keep_chicken_model(self, s)
    local kept_object = self.object_a
    self.object_a = self:spawn_attached_actor("CHICKEN", "", 7040889)
    self.object_a.hidden = 1
    self.object_a = kept_object
end

-- Hit by something, s[-1], and still alive: its health is filled up, and after a shot it runs away from the player.
-- After anything else the trigger is not set again, so later hits do nothing.
function part.on_hit(self, s)
    s:reserve(1)
    self:stop_script("hit")
    s:set_script_name("hit")
    local kept_object = self.object_a
    self.object_a = s[-1]
    -- Full health again.
    self:apply_character_defaults()
    -- 0x1C04: shot of the player (4), solid thing (0x400), target (0x800), 0x1000.
    local is_shot = self.object_a.collision_kind & 7172 ~= 0
    s:hold(kept_object)
    if not is_shot then
        self.object_a = s:take()
        return
    end
    self.object_a = s:take()
    self:pause_script("control")
    s:wait(1)
    -- It turns, and may run off the land into water.
    self:set_sense_flags(16)
    self:clear_sense_flags(262144)
    kept_object = self.object_a
    self.object_a = game.player
    -- The direction to the player plus half a turn: away from him.
    self:turn_to_yaw(4095 & self:angle_to(self.pos_x - self.object_a.pos_x, self.pos_z - self.object_a.pos_z) + 2048)
    self.object_a = kept_object
    local kept_mask = self.collision_mask
    -- 7: walls, floors and other actors.
    self.collision_mask = 7
    s:hold(kept_mask)
    self:push_anim()
    -- 14: is hit, 16: runs.
    self:set_anim(14)
    self:wait_anim_finished()
    self:set_anim(16)
    self:wait_anim_finished()
    self:pop_anim()
    self.collision_mask = s:take()
    self:clear_sense_flags(16)
    self:set_sense_flags(262144)
    self:on_event(part.on_hit, event.hit)
    self:resume_script("control")
    -- y grows downwards: it is below the water. It drowns and is back after 9000 frames, five minutes.
    if self.pos_y > self.water_y then
        game.debug_print("kfc drown!", self.pos_y, self.water_y)
        self:set_respawn_delay(9000)
        self:remove_self()
    end
end

-- Runs in a direction that the event gives. Event 32 is jetpack_refueled elsewhere and means something else here; no
-- script is known to send it to the bird.
-- s[-4]: direction relative to its own, s[-3]: how many times the running animation is played, s[-2]: the direction as
-- an angle, s[-1]: rounds left.
function part.run_away(self, s)
    s:reserve(4)
    self:stop_script("run")
    s:set_script_name("run")
    self:pause_script("control")
    s:wait(1)
    self:remove_trigger(event.used, part.carry_rider)
    self:set_sense_flags(16)
    s[-2] = s[-4] + self.rot_y & 4095
    self:turn_to_yaw(s[-2])
    local kept_mask = self.collision_mask
    self.collision_mask = 7
    s:hold(kept_mask)
    self:push_anim()
    self:set_anim(16)
    s[-1] = s[-3]
    while true do
        local rounds_left = s[-1]
        s[-1] = s[-1] - 1
        if rounds_left == 0 then
            break
        end
        self:wait_anim_finished()
        s:wait(1)
    end
    self:pop_anim()
    self.collision_mask = s:take()
    self:clear_sense_flags(16)
    self:on_event(part.run_away, event.jetpack_refueled)
    self:resume_script("control")
    -- y grows downwards: it is below the water. It drowns and is back after 9000 frames, five minutes.
    if self.pos_y > self.water_y then
        game.debug_print("kfc drown!", self.pos_y, self.water_y)
        self:set_respawn_delay(9000)
        self:remove_self()
    end
end

-- The rider got off, or is gone: the bird stands by itself again.
-- s[-1]: what it collided with before. For two frames walls and floors count too, so that it comes to stand properly.
function part.dismount(self, s)
    s:reserve(1)
    self.creator = 0
    self.object_a = 0
    self:remove_trigger(event.used)
    self:stop_script("control")
    s[-1] = self.collision_mask
    self.collision_mask = self.collision_mask | 3
    s:wait(2)
    self.collision_mask = s[-1]
    self:spawn_sibling(part.stand_idle)
end

-- Waits for a rider and moves about on the spot: animations 7 and 2 (the same one) and 1 in turns.
function part.stand_idle(self, s)
    self:stop_script("control")
    s:set_script_name("control")
    self.script_short_a = 1
    self:on_event(part.carry_rider, event.used)
    -- 0x86: floors (2), other actors (4), polygons of platforms and doors (0x80).
    self.collision_mask = 134
    -- 0x50404: the player in reach (4), runs its animation (0x10000), is kept on land (0x40000).
    self:replace_sense_flags(328708)
    while true do
        self:set_anim(7)
        self:wait_anim_finished()
        s:wait(1)
        self:set_anim(1)
        self:wait_anim_finished()
        s:wait(1)
        self:set_anim(7)
        self:wait_anim_finished()
        s:wait(1)
        self:set_anim(2)
        self:wait_anim_finished()
        s:wait(1)
        self:set_anim(7)
        self:wait_anim_finished()
        s:wait(1)
        self:set_anim(1)
        self:wait_anim_finished()
        s:wait(1)
        self:set_anim(7)
        self:wait_anim_finished()
        s:wait(1)
        self:set_anim(7)
        self:wait_anim_finished()
        s:wait(1)
        self:set_anim(2)
        self:wait_anim_finished()
        s:wait(1)
        self:set_anim(7)
        self:wait_anim_finished()
        s:wait(1)
    end
end

-- Somebody rides it: it is put to the rider's place and direction in every frame. Animations and shots are the rider's
-- business. Event used comes again when he gets off.
-- object_a: the rider, the one it was made for or else the player.
function part.carry_rider(self, s)
    self:stop_script("control")
    s:set_script_name("control")
    self.script_short_a = 100
    self:on_event(part.dismount, event.used)
    self.collision_mask = 0
    self.object_a = self.creator
    if self.creator == 0 then
        self.object_a = game.player
    end
    -- 0x20000: stays when the player is far away.
    self:replace_sense_flags(131072)
    while true do
        game.debug_print_value("on kfc")
        local rider_x = self.object_a.pos_x
        self.home_pos_x = rider_x
        self.pos_x = rider_x
        local rider_y = self.object_a.pos_y
        self.home_pos_y = rider_y
        self.pos_y = rider_y
        local rider_z = self.object_a.pos_z
        self.home_pos_z = rider_z
        self.pos_z = rider_z
        self.rot_x = self.object_a.rot_x
        self.rot_y = self.object_a.rot_y
        self.rot_z = self.object_a.rot_z
        if self.object_a.being_removed ~= 0 then
            break
        end
        s:wait(1)
    end
    self:spawn_sibling(part.dismount)
end

-- The player is near enough to mount: his animations for riding (set 1) are loaded, if he uses the basic set (0).
function part.load_ride_anims(self, s)
    self.object_b = game.player
    if self.object_b.active_anim_set == 0 then
        while game.is_player_anim_set_loaded() == 0 do
            s:wait(1)
        end
        game.select_player_anim_set(1, 0)
    end
    self:on_event(part.unload_ride_anims, event.player_out_of_reach)
    game.debug_print("load")
end

-- The player went away or the bird is gone: the place of the riding animations gets the set that he is likely to need,
-- 2 for the jetpack if he wears one, else 3 for swimming. While he uses a set other than the basic one, or rides,
-- nothing is loaded.
function part.unload_ride_anims(self, s)
    self.object_b = game.player
    local uses_other_set = b2i(self.object_b.active_anim_set ~= 0)
    if uses_other_set ~= 0 then
        s.result = uses_other_set
        s:wait(2)
        local kept_result = s.result
        self:on_event(part.load_ride_anims, event.player_in_reach)
        return s:ret(kept_result)
    end
    if self.object_b.mount == 0 then
        if self.object_b.jetpack == 0 then
            while game.is_player_anim_set_loaded() == 0 do
                s:wait(1)
            end
            game.select_player_anim_set(3, 0)
        else
            while game.is_player_anim_set_loaded() == 0 do
                s:wait(1)
            end
            game.select_player_anim_set(2, 0)
        end
    end
    local still_there = b2i(self.being_removed == 0)
    if still_there ~= 0 then
        self:on_event(part.load_ride_anims, event.player_in_reach)
    end
    game.debug_print("unload")
    return s:ret(still_there)
end

-- Dead: the player's animations are put right, then the script death plays manner 6 (bursts into pieces).
function part.on_killed(self, s)
    self.object_b = game.player
    if self.object_b.mount ~= 0 then
        s:call(part.unload_ride_anims)
    end
    self:remove_all_triggers()
    s:stop_other_scripts()
    self:spawn("death", 6)
end

-- Gone for good: its level flag is cleared, and all actors that need this flag go too.
function part.clear_own_level_flag(self, s)
    if self.script_int_a ~= 0 then
        self:clear_level_flag(self.script_int_a)
        game.remove_actors_without_flag()
    end
end
