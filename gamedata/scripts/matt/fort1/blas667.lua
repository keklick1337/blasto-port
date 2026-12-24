-- Script BLAS667 (OBJ) of the item FORT1 in MATT.
-- Evil Blasto in the fight: the player's double with 20000 health in the hall of the fortress. BLAS666 runs before it,
-- up to the end of his first scene. He runs, hops aside, shoots with a blue laser and fetches the pickups that lie
-- around (PWREVIL). His death opens the doors of the hall (HUBDOOR).
--
-- What the fields hold here:
--   object_a        the pickup he is after, 0 = none
--   script_int_a    moves until he looks for a pickup again
--   script_int_b    1 or -1: the side he turns to when he evades
--   script_int_c    666, by which the pickups know him
--   script_int_d    number of his special shot: 0 none (laser), 27 heat seeker, 28 ice
--   script_short_a  ticks he is still invisible
--   script_short_b  special shots left
--   script_short_c  while he is invisible: a clock, he only shoots while it is below 0 (count_invisibility);
--                   with the freezer also: shots he leaves out after he has shot at the frozen player
-- Animations: 0 stands, 1 stands (end of a run), 8 hops to his left, 9 hops to his right, 11 runs, 12 shoots, 15 dies.
script("BLAS667", "OBJ", function(self, s)
    local found
    self:spawn_sibling("setupAI")
    s:wait(1)
    -- The bar with his health on the screen.
    self:spawn("health", 0, self.health)
    -- Tells RISE666 that the fight has begun.
    found, self.script_short_a = self:get_shared_value("RISE666", 0)
    if found == 0 then
        self:create_shared_value("RISE666", 0, 1)
    end
    if self.gun == 0 then
        self:spawn("evilGun")
    end
    -- Collides with walls (1), floor (2), actors (4) and 0x80.
    self.collision_mask = 135
    -- 0x50018: watches the floor below (8), turns to his target (0x10), runs his animation (0x10000), stays on his kind
    -- of ground (0x40000). 0x20000: is not removed when the player is far away.
    self:replace_sense_flags(327704)
    self:set_sense_flags(131072)
    self.object_a = 0
    self.script_int_a = 0
    self.script_int_c = 666
    self.script_int_d = 0
    self.script_short_a = 0
    self.script_short_b = 0
    self.script_short_c = 0
    self:set_anim(0)
    self:on_event(part.on_removed, event.removed)
    self:on_event(part.on_pickup_taken, event.deflected)
    if game.scripts_blocked ~= 0 then
        return
    end
    self:stop_script("control")
    s:set_script_name("control")
    self:spawn_sibling(part.fight)
    self:on_event(part.on_killed, event.killed)
    self:on_event(part.on_hit, event.hit)
    -- He evades at a wall and at the edge of a floor.
    self:on_event(part.evade, event.touched_wall)
    self:on_event(part.evade, event.left_ground)
    self:turn_to_player()
    self:set_turn_divisor(4)
end)

-- The fight: one move after the other. Far away he runs to the player, near him he hops to one side or the other and
-- shoots. As soon as there is a pickup to be had he goes for it instead.
function part.fight(self, s)
    local side
    s:set_script_name("random")
    self.script_int_b = 1
    self:turn_to_player()
    while true do
        self.script_int_b = self.script_int_b * -1
        if self.script_int_a ~= 0 then
            self.script_int_a = self.script_int_a - 1
        end
        if self.script_int_a == 0 and self.object_a == 0 then
            self.object_a = self:find_nearest_special_powerup()
        end
        if self.object_a ~= 0 then
            break
        end
        -- 5760000 = 2400 squared.
        if self.player_distance_squared >= 5760000 then
            s:call(part.run_to_player)
        else
            side = game.random(2)
            if side ~= 0 then
                if side == 1 then
                    s:call(part.hop_right_and_shoot)
                end
            else
                s:call(part.hop_left_and_shoot)
            end
        end
    end
    self:spawn(part.fetch_pickup)
end

-- Runs beside fetch_pickup: when the pickup is gone (taken, or its shot_code is not 666 any more) he gives up, leaves
-- the pickups alone for ten moves and turns to the player again.
function part.watch_pickup(self, s)
    s:set_script_name("monitor")
    while self.object_a.being_removed == 0 and self.object_a.shot_code == 666 do
        s:wait(1)
    end
    self:stop_script("getpwr")
    self.script_int_a = 10
    self:turn_to_player()
    self.object_a = 0
    self:spawn(part.fight)
end

-- Runs to the pickup in object_a, with a hop or a curve now and then. Ends when the pickup is taken (on_pickup_taken)
-- or gone (watch_pickup).
function part.fetch_pickup(self, s)
    local move
    self:stop_script("getpwr")
    s:set_script_name("getpwr")
    self:stop_script("random")
    self:spawn(part.watch_pickup)
    -- Until he is within 1000 of it; the difference in height does not count.
    while 1000000 < self:distance_squared_to_point(self.object_a.pos_x, self.pos_y, self.object_a.pos_z) do
        self:set_sense_flags(16)
        self:turn_to_point(self.object_a.pos_x, self.pos_y, self.object_a.pos_z)
        self:spawn(part.speed_up, 60, 5)
        s:wait(20)
        -- 0: goes straight on.
        move = game.random(5)
        if move ~= 0 then
            if move ~= 1 then
                if move ~= 2 then
                    if move ~= 3 then
                        if move == 4 then
                            s:call(part.run_left_curve)
                        end
                    else
                        s:call(part.run_right_curve)
                    end
                else
                    s:call(part.hop_right_and_shoot)
                end
            else
                s:call(part.hop_left_and_shoot)
            end
        end
    end
    -- The last steps straight to it and more slowly, until he touches it.
    self:set_sense_flags(16)
    self:turn_to_point(self.object_a.pos_x, self.pos_y, self.object_a.pos_z)
    self:spawn(part.speed_up, 30, 5)
    while true do
        s:wait(5)
    end
end

-- He is hit: a remark of Blasto, a groan, and he evades unless he is after a pickup or evades already. While he is
-- invisible the hit makes him glow for half a second.
function part.on_hit(self, s)
    self:play_enemy_voice(-5)
    game.play_beam_grunt(self.pos_x, self.pos_y, self.pos_z)
    local no_pickup = self.object_a == 0
    local not_evading = self:signal_script("danger") == 0
    if no_pickup and not_evading then
        self:spawn(part.evade)
    end
    if self.script_short_a ~= 0 then
        self:spawn(part.glow, 15)
    end
    s:wait(1)
    self:on_event(part.on_hit, event.hit)
end

-- Runs while he is invisible: counts script_short_a down, then lets him come back. s[-1]: brightness of the end.
function part.count_invisibility(self, s)
    local ticks_left
    s:reserve(1)
    if self.script_short_a == 0 then
        return
    end
    -- Neither shadow nor gun.
    self.floor_found = 0
    if self.gun ~= 0 then
        self.gun.hidden = 1
    end
    while true do
        self.script_short_a = self.script_short_a - 1
        if self.script_short_a == 0 then
            break
        end
        -- script_short_c goes round from 2 to -6; he may shoot while it is below 0, six ticks of nine.
        if -6 >= self.script_short_c then
            self.script_short_c = 3
        end
        self.script_short_c = self.script_short_c - 1
        s:wait(1)
    end
    -- Flickers for 20 ticks.
    s[-1] = 20
    while true do
        ticks_left = s[-1]
        s[-1] = s[-1] - 1
        if ticks_left == 0 then
            break
        end
        self:set_vertex_tint(s[-1] & 1, 1, s[-1] * 10, s[-1] * 10, s[-1] * 10, 255)
        s:wait(1)
    end
    -- Mode 2: his usual colours again.
    self:set_vertex_tint(2, 1, 0, 0, 0, 255)
    if self.gun ~= 0 then
        self.gun.hidden = 0
    end
    self.floor_found = 1
end

-- Event 30, raised by a pickup (PWREVIL) he has reached; shot_code tells its kind.
function part.on_pickup_taken(self, s)
    local pickup_kind, old_gun, _
    s:set_script_name("pickup")
    self.script_int_a = 10
    self:stop_script("monitor")
    self:stop_script("getpwr")
    self.object_a = 0
    pickup_kind = self.shot_code
    if pickup_kind == 23 then
        -- Invisible for 30 seconds: drawn translucent in black, which adds nothing to the picture.
        self:set_vertex_tint(1, 1, 0, 0, 0, 255)
        self.script_short_a = 900
        self:spawn(part.count_invisibility)
    elseif pickup_kind == 4 then
        -- Ten heat seekers. 5133639 is the name "GUN" of the attachment, -1024 a quarter turn.
        if self.gun ~= 0 then
            old_gun = s:with(self.gun)
            old_gun:remove_self()
            _ = s:end_with()
        end
        self.gun = 0
        self.object_b = self:spawn_attached_actor("HEAT", "blasgun", 5133639)
        self.object_b.rot_x = -1024
        self.object_b.pos_y = 65
        self.object_b.pos_z = 65
        self.script_int_d = 27
        if self.script_short_a ~= 0 and self.object_b ~= 0 then
            self.object_b.hidden = 1
        end
        self.script_short_b = 10
    elseif pickup_kind ~= 6 then
        self.script_int_a = 0
    else
        -- Thirty shots of ice.
        if self.gun ~= 0 then
            old_gun = s:with(self.gun)
            old_gun:remove_self()
            _ = s:end_with()
        end
        self.gun = 0
        self.object_b = self:spawn_attached_actor("FREEZE", "blasgun", 5133639)
        self.object_b.rot_x = -1024
        self.object_b.pos_y = 65
        self.object_b.pos_z = 65
        self.script_int_d = 28
        if self.script_short_a ~= 0 and self.object_b ~= 0 then
            self.object_b.hidden = 1
        end
        self.script_short_b = 30
    end
    self:on_event(part.on_pickup_taken, event.deflected)
    if game.invisible == 0 then
        self:turn_to_player()
    end
    self:spawn(part.fight)
end

-- A move: runs at the player until he is within 2400 of him, or until there is a pickup; then shoots.
function part.run_to_player(self, s)
    self:spawn(part.speed_up, 60, 10)
    s:wait(12)
    while 5760000 < self.player_distance_squared and self.object_a == 0 do
        if self.script_int_a == 0 then
            self.object_a = self:find_nearest_special_powerup()
        end
        s:wait(12)
    end
    s:call(part.shoot)
    local result = s.result
    return s:ret(result)
end

-- Breaks off what he does and gets out of the way: after a hit, at a wall and at an edge, but not while he fetches a
-- pickup.
function part.evade(self, s)
    local way
    if self:signal_script("getpwr") ~= 0 then
        return
    end
    self:stop_script("random")
    self:stop_script("danger")
    s:set_script_name("danger")
    self:remove_trigger(event.left_ground)
    self:remove_trigger(event.touched_wall)
    self:spawn(part.slow_down, 0, 15)
    s:wait(4)
    if self.player_distance_squared >= 5760000 then
        -- Far from the player: turns away and hops, or runs a curve.
        way = game.random(3)
        if way == 0 then
            self.script_int_b = 1
            s:call(part.turn_and_hop_left)
        elseif way == 1 then
            self.script_int_b = -1
            s:call(part.turn_and_hop_right)
        elseif way == 2 then
            s:call(part.run_curve)
        end
    else
        -- Near him: two hops to the same side, looking at him.
        way = game.random(2)
        if way == 0 then
            self:spawn(part.slow_down, 0, 15)
            self:restart_anim(8)
            self:wait_anim_finished()
            self:restart_anim(0)
            s:wait(1)
            self:restart_anim(8)
            self:wait_anim_finished()
        elseif way == 1 then
            self:spawn(part.slow_down, 0, 15)
            self:restart_anim(9)
            self:wait_anim_finished()
            self:restart_anim(0)
            s:wait(1)
            self:restart_anim(9)
            self:wait_anim_finished()
        -- These two never happen: random(2) gives only 0 and 1.
        elseif way == 2 then
            self.script_int_b = -1
            s:call(part.turn_and_hop_left)
        elseif way == 3 then
            self.script_int_b = 1
            s:call(part.turn_and_hop_right)
        end
    end
    self:spawn(part.fight)
    s:wait(15)
    self:on_event(part.evade, event.left_ground)
    self:on_event(part.evade, event.touched_wall)
end

-- Turns for 4 to 7 ticks by 80 (7 degrees) to the side in script_int_b, then hops to his left once or twice.
-- s[-1]: first the ticks, then the hops left.
function part.turn_and_hop_left(self, s)
    local count_left
    s:reserve(1)
    self:spawn(part.slow_down, 0, 15)
    -- Bit 16 off: he does not turn to the player meanwhile.
    self:clear_sense_flags(16)
    s[-1] = 4 + game.random(4)
    while true do
        count_left = s[-1]
        s[-1] = s[-1] - 1
        if count_left == 0 then
            break
        end
        self.rot_y = self.rot_y + 80 * self.script_int_b
        s:wait(1)
    end
    s[-1] = game.random(2) + 1
    while true do
        count_left = s[-1]
        s[-1] = s[-1] - 1
        if count_left == 0 then
            break
        end
        self:restart_anim(8)
        self:wait_anim_finished()
        self:restart_anim(0)
        s:wait(2)
    end
    return s:ret(self:set_sense_flags(16))
end

-- The same with hops to his right.
function part.turn_and_hop_right(self, s)
    local count_left
    s:reserve(1)
    self:spawn(part.slow_down, 0, 15)
    self:clear_sense_flags(16)
    s[-1] = 4 + game.random(4)
    while true do
        count_left = s[-1]
        s[-1] = s[-1] - 1
        if count_left == 0 then
            break
        end
        self.rot_y = self.rot_y + 80 * self.script_int_b
        s:wait(1)
    end
    s[-1] = game.random(2) + 1
    while true do
        count_left = s[-1]
        s[-1] = s[-1] - 1
        if count_left == 0 then
            break
        end
        self:restart_anim(9)
        self:wait_anim_finished()
        self:restart_anim(0)
        s:wait(2)
    end
    return s:ret(self:set_sense_flags(16))
end

-- Runs a curve to the side in script_int_b.
function part.run_curve(self, s)
    local result
    if self.script_int_b >= 0 then
        s:call(part.run_right_curve)
        result = s.result
    else
        s:call(part.run_left_curve)
        result = s.result
    end
    return s:ret(result)
end

-- Starts running. s[-2]: the speed to reach, s[-1]: how much faster per tick.
function part.speed_up(self, s)
    s:reserve(2)
    self:stop_script("throttl")
    s:set_script_name("throttl")
    self:restart_anim(11)
    while self.forward_speed < s[-2] do
        s:wait(1)
        self.forward_speed = self.forward_speed + s[-1]
    end
    self.forward_speed = s[-2]
end

-- Gets slower. s[-2]: the speed to reach, s[-1]: how much slower per tick.
function part.slow_down(self, s)
    s:reserve(2)
    self:stop_script("throttl")
    s:set_script_name("throttl")
    while self.forward_speed > s[-2] do
        s:wait(1)
        self.forward_speed = self.forward_speed - s[-1]
    end
    self.forward_speed = s[-2]
    -- He stands now: ends the running animation (11, or 16, which has the same frames).
    if self.forward_speed == 0 and (self.anim_id == 16 or self.anim_id == 11) then
        self:restart_anim(1)
    end
end

-- Runs for 10 to 19 ticks and turns to his left by 40 (3.5 degrees) in each. s[-1]: ticks left.
function part.run_left_curve(self, s)
    local ticks_left
    s:reserve(1)
    self:clear_sense_flags(16)
    self:spawn(part.speed_up, 60, 10)
    s[-1] = 10 + game.random(10)
    while true do
        ticks_left = s[-1]
        s[-1] = s[-1] - 1
        if ticks_left == 0 then
            break
        end
        self.rot_y = self.rot_y - 40
        s:wait(1)
    end
    return s:ret(self:set_sense_flags(16))
end

-- The same to his right.
function part.run_right_curve(self, s)
    local ticks_left
    s:reserve(1)
    self:clear_sense_flags(16)
    self:spawn(part.speed_up, 60, 10)
    s[-1] = 10 + game.random(10)
    while true do
        ticks_left = s[-1]
        s[-1] = s[-1] - 1
        if ticks_left == 0 then
            break
        end
        self.rot_y = self.rot_y + 40
        s:wait(1)
    end
    return s:ret(self:set_sense_flags(16))
end

-- A move: one to three hops to his left. After each he shoots by chance (1 of 2), but not on the way to a pickup.
-- s[-1]: hops left.
function part.hop_left_and_shoot(self, s)
    local hops_left
    s:reserve(1)
    self:spawn(part.slow_down, 0, 15)
    s[-1] = game.random(3) + 1
    while true do
        hops_left = s[-1]
        s[-1] = s[-1] - 1
        if hops_left == 0 then
            break
        end
        self:restart_anim(8)
        self:wait_anim_finished()
        local no_pickup = self.object_a == 0
        local wants_to_shoot = game.random(2)
        if no_pickup and wants_to_shoot ~= 0 then
            s:call(part.shoot)
        end
    end
    return s:ret(hops_left)
end

-- The same to his right.
function part.hop_right_and_shoot(self, s)
    local hops_left
    s:reserve(1)
    self:spawn(part.slow_down, 0, 15)
    s[-1] = game.random(3) + 1
    while true do
        hops_left = s[-1]
        s[-1] = s[-1] - 1
        if hops_left == 0 then
            break
        end
        self:restart_anim(9)
        self:wait_anim_finished()
        local no_pickup = self.object_a == 0
        local wants_to_shoot = game.random(2)
        if no_pickup and wants_to_shoot ~= 0 then
            s:call(part.shoot)
        end
    end
    return s:ret(hops_left)
end

-- Raises the gun: waits until the shooting animation (frames 40 to 54) has come to frame 43. The low 8 bits of
-- anim_frame are the fraction.
function part.raise_gun(self, s)
    local still_raising
    self:restart_anim(12)
    s:wait(1)
    while true do
        still_raising = b2i(sar(self.anim_frame, 8) < 43)
        if still_raising == 0 then
            break
        end
        s:wait(2)
    end
    return s:ret(still_raising)
end

-- While he is invisible: shows him as a faint grey glow for s[-1] ticks, when he shoots or is hit.
function part.glow(self, s)
    s:reserve(1)
    if self.script_short_a == 0 then
        return
    end
    self:stop_script("glow")
    s:set_script_name("glow")
    self:set_vertex_tint(1, 1, 10, 10, 10, 255)
    s:wait(s[-1])
    if self.script_short_a == 0 then
        return
    end
    self:set_vertex_tint(1, 1, 0, 0, 0, 255)
end

-- One shot with what he has. All shots come from the same point beside bone 0. The damage 672 (0x2A0) is a mark: a
-- laser with it raises the event frozen when it hits the player, and that breaks the block of ice (bFrozen).
function part.shoot(self, s)
    local result, player, _
    self:spawn(part.slow_down, 0, 15)
    self:set_turn_divisor(2)
    if self.script_short_a == 0 or self.script_short_c < 0 then
        local special_shot = self.script_int_d
        if special_shot == 0 then
            -- 3302411 = 0x32640B: laser (0x0B) in the colour 0, 0x32, 0x64. Its sound is number 28 of the bank "bl01"
            -- (825257058) with a pitch by chance, therefore the shot itself is mute.
            s:call(part.raise_gun)
            self:spawn(part.glow, 7)
            game.set_shots_muted(1)
            self:spawn("randSnd", 825257058, 28, 5)
            self.object_b = self:fire_shot_from_bone_point(3302411, 150, -410, 520, 0)
            self.object_b.damage = 672
            game.set_shots_muted(0)
        elseif special_shot == 28 then
            s:call(part.raise_gun)
            self:spawn(part.glow, 10)
            self.object_b = game.player
            player = s:with(self.object_b)
            local player_frozen = player:signal_script("frozen")
            _ = s:end_with()
            if player_frozen ~= 0 then
                -- The player is a block of ice: the laser breaks him. Then no ice for the next six shots.
                self.object_b = self:fire_shot_from_bone_point(3302411, 150, -410, 520, 0)
                self.object_b.damage = 672
                self.script_short_c = 6
            elseif self.script_short_c <= 0 then
                self.object_b = self:fire_shot_from_bone_point(28, 150, -410, 520, 0)
                if self.object_b ~= 0 then
                    -- The shot hisses on its way (sound 15).
                    local ice_shot = s:with(self.object_b)
                    ice_shot:spawn("SLINKO", 825257058, 15, 666)
                    _ = s:end_with()
                    -- Purpose of this number unknown.
                    self.object_b.health = 616
                end
            else
                self.script_short_c = self.script_short_c - 1
            end
        elseif special_shot == 27 then
            s:call(part.raise_gun)
            self:spawn(part.glow, 10)
            -- object_a is needed for the shot; the pickup in it is kept and put back below.
            local kept_pickup = self.object_a
            self.object_a = self:fire_shot_from_bone_point(27, 150, -410, 520, 0)
            self.object_b = game.player
            s:hold(kept_pickup)
            player = s:with(self.object_b)
            local is_frozen = player:signal_script("frozen")
            _ = s:end_with()
            if is_frozen ~= 0 then
                -- Meant to break the ice, but for a heat seeker the game asks for the damage of the shooter, not this.
                self.object_a.damage = 672
            end
            self.object_a = s:take()
        end
    end
    self:set_turn_divisor(4)
    -- A special weapon has one shot less, also when he did not really shoot. After the last he gets his gun back.
    result = self.script_int_d
    if result ~= 0 then
        self.script_short_b = self.script_short_b - 1
        result = b2i(self.script_short_b == 0)
        if result ~= 0 then
            self.script_int_d = 0
            self:spawn("evilGun")
            result = 0
        end
    end
    s.result = result
    s:wait(5)
    result = s.result
    return s:ret(result)
end

-- He is gone for good: opens the doors of the hall (666DEAD), lets the pause menu lead back here, sets switch 66 and
-- shows the text about it. s[-1]: old values, not used.
function part.on_removed(self, s)
    local found
    s:reserve(1)
    found, s[-1] = self:get_shared_value("666DEAD", 0)
    if found == 0 then
        self:create_shared_value("666DEAD", 0, 1)
    end
    game.set_epod_seen()
    found, s[-1] = self:get_shared_value("SWITCH", 66)
    if found ~= 0 then
        self:set_shared_value("SWITCH", 66, 1)
    else
        self:create_shared_value("SWITCH", 66, 1)
    end
    local the_game = s:with(game)
    the_game:spawn("EVILMSG")
    local _ = s:end_with()
end

-- His health is used up: falls, lies there and disappears in a cloud.
function part.on_killed(self, s)
    -- Looks like a mistake of the original: a field of unknown meaning, usually 0, stands for the number of the event.
    self:remove_trigger(self.unknown_474)
    self:remove_trigger(event.killed)
    self:remove_trigger(event.left_ground)
    self:remove_trigger(event.touched_wall)
    self:remove_trigger(event.hit)
    self:stop_script("die")
    s:set_script_name("die")
    self:stop_script("danger")
    self:stop_script("random")
    self.forward_speed = 0
    self.vel_x = 0
    self.vel_y = 0
    self.vel_z = 0
    self:restart_anim(15)
    self:wait_anim_finished()
    -- Bit 0x10000 off: the animation stands still at its end.
    self.sense_flags = self.sense_flags & -65537
    self.damage = 0
    -- He never comes back.
    self:set_respawn_delay(-1)
    local cloud_x = self.pos_x
    local cloud_y = self.pos_y
    local cloud_z = self.pos_z
    local the_game = s:with(game)
    the_game:spawn(at("diefx"), cloud_x, cloud_y, cloud_z)
    local _ = s:end_with()
    self:remove_self()
end
