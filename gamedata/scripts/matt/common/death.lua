-- Script death (OBJ) of the item COMMON in MATT.
-- The end of an enemy: most enemies start it when their health is gone, with a number that says how they die. Each
-- kind has a subroutine with its explosion, its flying pieces and its sounds; then the actor is removed.
-- s[-2]: the kind of death. s[-1]: the damage the enemy did by touching (only the jelly fish needs it).
-- The kinds 1, 3, 4, 8, 18 and 21 are used by no script of the game. The spider mother asks for 12, which is not
-- there: she is just gone.
--
-- What the effects are given:
--   bigBoom: billboard, x, y, z, width, size, how many, colour, emitter, longest pause
--   shrapnl: billboard of the pieces, colour (0xRRGGBB), trail, size, x, y, z, how many + 1, speed sideways, speed up
--   scrflsh: frames, red, green, blue, translucent
script("death", "OBJ", function(self, s)
    local _
    s:reserve(2)
    -- Odd: the event number comes out of a field that has nothing to do with events. It is mostly 0, message_received.
    self:remove_trigger(self.unknown_474)
    self:remove_trigger(event.killed)
    self:stop_script("die")
    s:set_script_name("die")
    self:stop_script("control")
    self:stop_script("hit")
    self:stop_all_loop_sounds()
    s[-1] = self.damage
    self.damage = 0
    -- Never comes back, unless a kind below says otherwise.
    self:set_respawn_delay(-1)
    self.collision_kind = 0
    -- Stops turning: keeps the direction it looks in.
    self:turn_to_yaw(self.rot_y)
    local death_kind = s[-2]
    -- 1: falls down; comes back after a second.
    if death_kind == 1 then
        self:set_respawn_delay(30)
        s:call(part.fall_down)
        self:remove_self()
        return
    end
    -- 2: falls down, the usual death of aliens that are shot. Without mask bit 4 no other actor stops him.
    if death_kind == 2 then
        self.collision_mask = self.collision_mask & -5
        s:call(part.fall_down)
        self:remove_self()
        return
    end
    if death_kind == 3 then
        s:call(part.fall_down)
        s:call(part.swell_and_shrink)
        self:remove_self()
        return
    end
    if death_kind == 4 then
        s:call(part.fall_down)
        s:call(part.shrink_away)
        self:remove_self()
        return
    end
    -- 5: jelly fish. The part removes the actor by itself.
    if death_kind == 5 then
        self:spawn(part.burst_jelly, s[-1])
        return
    end
    -- 6: bursts into bits of alien.
    if death_kind == 6 then
        game.create_emitter(12, self.pos_x, self.pos_y, self.pos_z, 8, 0)
        s:call(part.puff_green_smoke)
        self:remove_self()
        return
    end
    -- 16: flying eye robot.
    if death_kind == 16 then
        s:call(part.burst_eyebot)
        self:remove_self()
        return
    end
    if death_kind == 8 then
        s:call(part.fall_to_pieces)
        self:remove_self()
        return
    end
    -- 10: the head of the large robot in FORT5.
    if death_kind == 10 then
        s:call(part.explode_robot_head)
        self:remove_self()
        return
    end
    -- 11: the big flying eye in CITY1.
    if death_kind == 11 then
        s:call(part.explode_eye_boss)
        self:remove_self()
        return
    end
    -- 13: saucer.
    if death_kind == 13 then
        s:call(part.explode_saucer)
        self:remove_self()
        return
    end
    -- 22: tank.
    if death_kind == 22 then
        s:call(part.explode_tank)
        self:remove_self()
        return
    end
    -- 14: the sheik.
    if death_kind == 14 then
        s:call(part.explode_sheik)
        self:remove_self()
        return
    end
    -- 15: the two robots in FORT5.
    if death_kind == 15 then
        s:call(part.explode_robot)
        self:remove_self()
        return
    end
    -- 17: fish; 18: the same, but it comes back after a second.
    if death_kind ~= 18 then
        if death_kind ~= 17 then
            -- 19: one of the giants.
            if death_kind == 19 then
                s:call(part.explode_giant)
                self:remove_self()
                return
            end
            -- 20: hover board.
            if death_kind == 20 then
                s:call(part.explode_hover_board)
                self:remove_self()
                return
            end
            -- 21: only the flash and the smoke of a body that vanishes.
            if death_kind == 21 then
                local body_x = self.pos_x
                local body_y = self.pos_y
                local body_z = self.pos_z
                local world = s:with(game)
                world:spawn(at("diefx"), body_x, body_y, body_z)
                _ = s:end_with()
                self:remove_self()
                return
            end
            -- 23: exploding box.
            if death_kind == 23 then
                s:call(part.explode_box)
                self:remove_self()
                return
            end
            if death_kind ~= 24 then
                self:remove_self()
                return
            end
            -- 24: robot policeman.
            s:call(part.explode_cop)
            self:remove_self()
            return
        end
    else
        self:set_respawn_delay(30)
    end
    s:call(part.burst_fish)
    self:remove_self()
end)

-- Subroutine for the exploding box: a large explosion with dark red splinters.
function part.explode_box(self, s)
    local _
    self.hidden = 1
    self:play_sound("amfx", 4)
    game.set_emitter_color(game.create_emitter(8, self.pos_x, self.pos_y, self.pos_z, 16, 200), 120, 30, 30)
    game.set_billboard_size(self:create_billboard(1, self.pos_x, self.pos_y, self.pos_z, 0), 200)
    local middle_x = self.pos_x
    local middle_y = i32(self.pos_y - sar(self.height, 1))
    local middle_z = self.pos_z
    -- The effects run on the game, so they go on when this actor is gone. 7872030 = 0x781E1E, dark red.
    local world = s:with(game)
    world:spawn(at("shrapnl"), 33, 7872030, 1, 15, middle_x, middle_y, middle_z, 3, 150, 150)
    _ = s:end_with()
    return s:ret(150)
end

-- Subroutine for the hover board: metal bits, grey splinters and what is left of the rider.
function part.explode_hover_board(self, s)
    local _
    self.hidden = 1
    self:play_sound("amfx", 4)
    game.create_emitter(18, self.pos_x, self.pos_y, self.pos_z, 8, 0)
    game.set_emitter_color(game.create_emitter(8, self.pos_x, self.pos_y, self.pos_z, 8, 0), 80, 80, 80)
    game.create_emitter(12, self.pos_x, self.pos_y - 150, self.pos_z, 8, 0)
    game.set_billboard_size(self:create_billboard(1, self.pos_x, self.pos_y, self.pos_z, 0), 80)
    local middle_x = self.pos_x
    local middle_y = i32(self.pos_y - sar(self.height, 1))
    local middle_z = self.pos_z
    local world = s:with(game)
    world:spawn(at("shrapnl"), 34, 0, 1, 15, middle_x, middle_y, middle_z, 3, 150, 150)
    _ = s:end_with()
    return s:ret(game.create_emitter(9, self.pos_x, self.pos_y, self.pos_z, 8, 0))
end

-- Subroutine for fish: bits, bubbles and a dark cloud. s[-1]: height of the middle, s[-2]: the billboard.
function part.burst_fish(self, s)
    local _
    s:reserve(2)
    s[-1] = self.pos_y - sar(self.height, 1)
    -- In spite of its name the command gives the height of the water surface; y grows downwards.
    local water_y = game.get_ground_height(self.pos_x, self.pos_z)
    -- Large pieces only under water.
    if water_y < i32(self.pos_y - sar(self.height, 1)) then
        local middle_x = self.pos_x
        local middle_y = s[-1]
        local middle_z = self.pos_z
        local world = s:with(game)
        world:spawn(at("shrapnl"), 37, 0, 3, 20, middle_x, middle_y, middle_z, 2, 100, 100)
        _ = s:end_with()
    end
    game.create_emitter(21, self.pos_x, s[-1], self.pos_z, 16, 0)
    game.create_emitter(3, self.pos_x, s[-1], self.pos_z, 16, 0)
    game.create_emitter(9, self.pos_x, s[-1], self.pos_z, 8, 0)
    game.create_emitter(0, self.pos_x, s[-1], self.pos_z, 8, 0)
    -- The sound of bubbles.
    self:spawn_sibling("RANDBUB")
    s[-2] = self:create_billboard(28, self.pos_x, s[-1], self.pos_z, 0)
    game.set_billboard_size(s[-2], 40)
    return s:ret(game.set_billboard_color(s[-2], 60, 30, 30))
end

-- Subroutine for the small flying eye robot.
function part.burst_eyebot(self, s)
    local _
    self.hidden = 1
    game.set_billboard_size(self:create_billboard(1, self.pos_x, self.pos_y, self.pos_z, 0), 30)
    self:play_sound("amfx", 3)
    game.create_emitter(13, self.pos_x, self.pos_y, self.pos_z, 12, 0)
    game.create_emitter(9, self.pos_x, self.pos_y, self.pos_z, 8, 0)
    local middle_x = self.pos_x
    local middle_y = i32(self.pos_y - sar(self.height, 1))
    local middle_z = self.pos_z
    local world = s:with(game)
    world:spawn(at("shrapnl"), 33, 0, 1, 12, middle_x, middle_y, middle_z, 2, 100, 100)
    _ = s:end_with()
    return s:ret(100)
end

-- Jelly fish: bursts into jelly and is gone. s[-4]: the damage it did by touching; the second kind of jelly fish
-- (JELLYB) has 666, and its bits are green. s[-3]: the billboard, s[-2]: colour of the pieces, s[-1]: the emitter.
function part.burst_jelly(self, s)
    local _
    s:reserve(4)
    if s[-4] ~= 666 then
        s[-2] = 0
    else
        -- 7680 = 0x001E00, dark green.
        s[-2] = 7680
    end
    self.hidden = 1
    -- Sense 65536 runs the animation.
    self:clear_sense_flags(65536)
    self:play_sound("amfx", 3)
    self:play_sound("bl01", 37)
    s[-1] = game.create_emitter(17, self.pos_x, self.pos_y, self.pos_z, 8, 0)
    if s[-4] == 666 then
        game.set_emitter_color(s[-1], 0, 30, 0)
    end
    game.create_emitter(3, self.pos_x, self.pos_y, self.pos_z, 8, 0)
    local cloud = self:create_billboard(28, self.pos_x, self.pos_y - 170, self.pos_z, 0)
    s[-3] = cloud
    game.set_billboard_color(cloud, 80, 0, 65)
    game.set_billboard_size(s[-3], 45)
    local color = s[-2]
    local middle_x = self.pos_x
    local middle_y = i32(self.pos_y - sar(self.height, 1))
    local middle_z = self.pos_z
    local world = s:with(game)
    world:spawn(at("shrapnl"), 36, color, 2, 14, middle_x, middle_y, middle_z, 2, 100, 100)
    _ = s:end_with()
    self:remove_self()
end

-- Subroutine for the sheik: grey explosions, coloured smoke and pieces of him. The script waits half a second.
function part.explode_sheik(self, s)
    local world, _
    s:reserve(1)
    self.hidden = 1
    local center_x = self.pos_x
    local center_y = i32(self.pos_y - 600)
    local center_z = self.pos_z
    -- 9868800 = 0x00969600: red 0, green 150, blue 150.
    world = s:with(game)
    world:spawn(at("bigBoom"), 10, center_x, center_y, center_z, 150, 80, 6, 9868800, 0, 6)
    _ = s:end_with()
    game.set_emitter_color(game.create_emitter(3, self.pos_x, self.pos_y - 600, self.pos_z, 32, 0), 20, 120, 90)
    game.set_emitter_color(game.create_emitter(3, self.pos_x, self.pos_y - 600, self.pos_z, 32, 0), 120, 120, 40)
    s:wait(2)
    game.create_emitter(19, self.pos_x, self.pos_y - 600, self.pos_z, 16, 0)
    center_x = self.pos_x
    center_y = i32(self.pos_y - sar(self.height, 1))
    center_z = self.pos_z
    world = s:with(game)
    world:spawn(at("shrapnl"), 35, 0, 2, 15, center_x, center_y, center_z, 3, 150, 150)
    _ = s:end_with()
    -- The number given back is only the last one used; s.result carries it over the wait.
    local result = 150
    s.result = result
    s:wait(15)
    result = s.result
    return s:ret(result)
end

-- Subroutine for the saucer. Afterwards the group knows that one saucer less is there (group.object_a is their number).
function part.explode_saucer(self, s)
    local world, _
    self:clear_sense_flags(65536)
    self:play_sound("amfx", 4)
    local center_x = self.pos_x
    local center_y = i32(self.pos_y - 350)
    local center_z = self.pos_z
    world = s:with(game)
    world:spawn(at("bigBoom"), 1, center_x, center_y, center_z, 350, 69, 8, 0, 0, 6)
    _ = s:end_with()
    s:wait(2)
    game.create_emitter(18, self.pos_x, self.pos_y, self.pos_z, 8, 0)
    game.set_emitter_color(game.create_emitter(8, self.pos_x, self.pos_y, self.pos_z, 8, 0), 80, 80, 80)
    center_x = self.pos_x
    center_y = i32(self.pos_y - sar(self.height, 1))
    center_z = self.pos_z
    world = s:with(game)
    world:spawn(at("shrapnl"), 34, 0, 1, 15, center_x, center_y, center_z, 3, 150, 150)
    _ = s:end_with()
    game.create_emitter(27, self.pos_x, self.pos_y, self.pos_z, 8, 0)
    game.create_emitter(8, self.pos_x, self.pos_y, self.pos_z, 8, 0)
    local saucers = self.group.object_a
    self.group.object_a = self.group.object_a - 1
    return s:ret(saucers)
end

-- Subroutine for the tank: explosions, violet splinters, then the model itself falls to pieces.
function part.explode_tank(self, s)
    local world, _
    self:clear_sense_flags(65536)
    self:play_sound("amfx", 4)
    local center_x = self.pos_x
    local center_y = i32(self.pos_y - 220)
    local center_z = self.pos_z
    world = s:with(game)
    world:spawn(at("bigBoom"), 1, center_x, center_y, center_z, 350, 80, 10, 0, 0, 6)
    _ = s:end_with()
    s:wait(2)
    game.create_emitter(18, self.pos_x, self.pos_y, self.pos_z, 16, 0)
    game.set_emitter_color(game.create_emitter(8, self.pos_x, self.pos_y - 220, self.pos_z, 16, 250), 100, 20, 100)
    center_x = self.pos_x
    center_y = i32(self.pos_y - sar(self.height, 1))
    center_z = self.pos_z
    world = s:with(game)
    world:spawn(at("shrapnl"), 34, 0, 1, 15, center_x, center_y, center_z, 3, 150, 150)
    _ = s:end_with()
    s:call(part.fall_to_pieces)
    local result = s.result
    return s:ret(result)
end

-- Subroutine: green smoke around an alien that bursts.
function part.puff_green_smoke(self, s)
    return s:ret(game.create_emitter(3, self.pos_x, self.pos_y, self.pos_z, 20, 0))
end

-- Subroutine: plays the animation of dying (15) to its end and lets the body vanish in a flash with smoke.
function part.fall_down(self, s)
    local _
    -- Flag 65536: it was just charging a shot and has a glow for it.
    if self.flags & 65536 ~= 0 then
        game.destroy_billboards(self.billboards)
        self.billboards = 0
    end
    self:set_anim(15)
    self:wait_anim_finished()
    self:replace_sense_flags(0)
    local body_x = self.pos_x
    local body_y = self.pos_y
    local body_z = self.pos_z
    local result = self.pos_z
    local world = s:with(game)
    world:spawn(at("diefx"), body_x, body_y, body_z)
    _ = s:end_with()
    return s:ret(result)
end

-- Subroutine: the body swells and shrinks twice (4096 = usual size), the second time only half as far.
-- s[-2]: how many times are left, s[-1]: the largest size.
function part.swell_and_shrink(self, s)
    local times_left
    s:reserve(2)
    s[-1] = 3500
    s[-2] = 3
    while true do
        s[-2] = s[-2] - 1
        times_left = s[-2]
        if times_left == 0 then
            break
        end
        while self.scale_x < s[-1] do
            local larger = self.scale_x + 700
            self.scale_x = larger
            self.scale_y = larger
            self.scale_z = larger
            s:wait(1)
        end
        while self.scale_x > 200 do
            local smaller = self.scale_x - 700
            self.scale_x = smaller
            self.scale_y = smaller
            self.scale_z = smaller
            s:wait(1)
        end
        s[-1] = idiv(s[-1], 2)
        s:wait(1)
    end
    return s:ret(times_left)
end

-- Subroutine: the body becomes smaller until nearly nothing is left of it.
function part.shrink_away(self, s)
    local goes_on
    while true do
        goes_on = b2i(self.scale_x > 200)
        if goes_on == 0 then
            break
        end
        local smaller = self.scale_x - 500
        self.scale_x = smaller
        self.scale_y = smaller
        self.scale_z = smaller
        s:wait(1)
    end
    return s:ret(goes_on)
end

-- Runs beside the large explosions: two more bangs, at times that differ a little. s[-1]: the first delay.
function part.sound_two_bangs(self, s)
    s:reserve(1)
    local delay = game.random(6)
    s[-1] = delay
    s:wait(3 + delay)
    self:play_sound("amfx", 5)
    s:wait(3 + (6 - s[-1]))
    self:play_sound("amfx", 4)
end

-- Subroutine for the head of the large robot. The script waits a second.
function part.explode_robot_head(self, s)
    local world, _
    self.hidden = 1
    self:clear_sense_flags(65536)
    local boom_x = self.pos_x
    local boom_y = i32(self.pos_y - sar(self.height, 1))
    local boom_z = self.pos_z
    world = s:with(game)
    world:spawn(at("bigBoom"), 1, boom_x, boom_y, boom_z, 350, 50, 12, 0, 9, 6)
    _ = s:end_with()
    self:spawn(part.sound_two_bangs)
    game.create_emitter(18, self.pos_x, self.pos_y - 350, self.pos_z, 16, 250)
    local pieces_x = self.pos_x
    local pieces_y = i32(self.pos_y - 100 - sar(self.height, 1))
    local pieces_z = self.pos_z
    world = s:with(game)
    world:spawn(at("shrapnl"), 34, 0, 1, 20, pieces_x, pieces_y, pieces_z, 6, 200, 200)
    _ = s:end_with()
    -- The number given back is only the last one used.
    local result = 200
    s.result = result
    s:wait(30)
    result = s.result
    return s:ret(result)
end

-- Shakes the picture without end, every 3 frames. Not used in this file: the robot ROBOTB starts it.
function part.keep_shaking_camera(self, s)
    local _
    while true do
        local strength = i32(800 + game.random(800))
        _ = s:with(game)
        game.shake_camera(strength)
        _ = s:end_with()
        s:wait(3)
    end
end

-- Subroutine for the robots in FORT5. s[-3] to s[-1]: the point of the explosion.
function part.explode_robot(self, s)
    local world, _
    s:reserve(3)
    self:clear_sense_flags(65536)
    -- The robot itself, not a part that hangs on another actor.
    if self.parent == 0 then
        -- A point behind it and a little below its position, turned the way it looks.
        s[-3] = 0
        s[-2] = 300
        s[-1] = -600
        local world_x, world_y, world_z = self:local_to_world(s[-3], s[-2], s[-1], 1)
        s[-3] = world_x
        s[-2] = world_y
        s[-1] = world_z
        -- A red flash over the whole picture, then a wide and a narrow cloud of explosions.
        world = s:with(game)
        world:spawn(at("scrflsh"), 5, 255, 0, 0, 1)
        _ = s:end_with()
        local wide_x = s[-3]
        local wide_y = s[-2]
        local wide_z = s[-1]
        world = s:with(game)
        world:spawn(at("bigBoom"), 1, wide_x, wide_y, wide_z, 1500, 200, 16, 0, 9, 6)
        _ = s:end_with()
        local narrow_x = s[-3]
        local narrow_y = s[-2]
        local narrow_z = s[-1]
        world = s:with(game)
        world:spawn(at("bigBoom"), 1, narrow_x, narrow_y, narrow_z, 1000, 100, 16, 0, 9, 6)
        _ = s:end_with()
        self:spawn(part.sound_two_bangs)
        game.create_emitter(18, s[-3], s[-2], s[-1], 16, 250)
        local pieces_x = s[-3]
        local pieces_y = s[-2]
        local pieces_z = s[-1]
        world = s:with(game)
        world:spawn(at("shrapnl"), 34, 0, 1, 20, pieces_x, pieces_y, pieces_z, 7, 200, 200)
        _ = s:end_with()
        -- Blocks begin to fall from the roof around the player.
        self.object_a = game.player
        local player = s:with(self.object_a)
        player:spawn("byeRoof")
        _ = s:end_with()
    end
    self.hidden = 1
    -- Only a robot that another actor made: that one is told of the death.
    local result = b2i(self.parent == 0 and self.creator ~= 0)
    if result ~= 0 then
        -- Yellow, red and at last a long white flash.
        s:wait(5)
        world = s:with(game)
        world:spawn(at("scrflsh"), 5, 255, 250, 0, 1)
        _ = s:end_with()
        s:wait(5)
        world = s:with(game)
        world:spawn(at("scrflsh"), 5, 255, 0, 0, 1)
        _ = s:end_with()
        s:wait(5)
        world = s:with(game)
        world:spawn(at("scrflsh"), 30, 255, 255, 255, 1)
        _ = s:end_with()
        -- 30 is event.deflected, which the scripts use as a plain signal.
        local maker = s:with(self.creator)
        maker:raise_event(30)
        _ = s:end_with()
        -- "ROBOSS" = 1 also ends the falling of the roof.
        result = self:set_shared_value("ROBOSS", 0, 1)
    end
    return s:ret(result)
end

-- Subroutine for the giants of CITY1 and FORT8: two clouds of explosions, many pieces, then the model falls apart.
-- s[-1]: height of the middle.
function part.explode_giant(self, s)
    local world, _
    s:reserve(1)
    s[-1] = self.pos_y - sar(self.height, 1)
    self:clear_sense_flags(65536)
    local wide_x = self.pos_x
    local wide_y = s[-1]
    local wide_z = self.pos_z
    world = s:with(game)
    world:spawn(at("bigBoom"), 1, wide_x, wide_y, wide_z, 500, 100, 16, 0, 9, 6)
    _ = s:end_with()
    local narrow_x = self.pos_x
    local narrow_y = s[-1]
    local narrow_z = self.pos_z
    world = s:with(game)
    world:spawn(at("bigBoom"), 1, narrow_x, narrow_y, narrow_z, 300, 50, 16, 0, 9, 6)
    _ = s:end_with()
    self:spawn(part.sound_two_bangs)
    game.create_emitter(22, self.pos_x, s[-1], self.pos_z, 16, 250)
    local pieces_x = self.pos_x
    local pieces_y = s[-1]
    local pieces_z = self.pos_z
    world = s:with(game)
    world:spawn(at("shrapnl"), 38, 0, 3, 40, pieces_x, pieces_y, pieces_z, 3, 200, 200)
    _ = s:end_with()
    s:call(part.fall_to_pieces)
    local result = s.result
    return s:ret(result)
end

-- Subroutine for the big flying eye: explosions with sparks and with bits of the eye, then the model falls apart.
function part.explode_eye_boss(self, s)
    local world, _
    self:play_sound("amfx", 4)
    self:spawn(part.sound_two_bangs)
    local first_x = self.pos_x
    local first_y = i32(self.pos_y - 100 - sar(self.height, 1))
    local first_z = self.pos_z
    world = s:with(game)
    world:spawn(at("bigBoom"), 1, first_x, first_y, first_z, 400, 80, 6, 0, 1, 6)
    _ = s:end_with()
    local second_x = self.pos_x
    local second_y = i32(self.pos_y - 100 - sar(self.height, 1))
    local second_z = self.pos_z
    world = s:with(game)
    world:spawn(at("bigBoom"), 1, second_x, second_y, second_z, 400, 80, 6, 0, 18, 6)
    _ = s:end_with()
    s:wait(2)
    game.create_emitter(18, self.pos_x, self.pos_y - 350, self.pos_z, 16, 250)
    local pieces_x = self.pos_x
    local pieces_y = i32(self.pos_y - 100 - sar(self.height, 1))
    local pieces_z = self.pos_z
    world = s:with(game)
    world:spawn(at("shrapnl"), 34, 0, 1, 20, pieces_x, pieces_y, pieces_z, 4, 200, 200)
    _ = s:end_with()
    s:call(part.fall_to_pieces)
    local result = s.result
    return s:ret(result)
end

-- Subroutine for the robot policeman: an explosion with grey and violet splinters.
function part.explode_cop(self, s)
    local _
    self.hidden = 1
    self:play_sound("amfx", 4)
    game.create_emitter(18, self.pos_x, self.pos_y - sar(self.height, 1), self.pos_z, 8, 0)
    game.set_emitter_color(game.create_emitter(8, self.pos_x, self.pos_y - sar(self.height, 1), self.pos_z, 8, 0), 80, 80, 80)
    game.set_billboard_size(self:create_billboard(1, self.pos_x, self.pos_y - sar(self.height, 1), self.pos_z, 0), 120)
    local middle_x = self.pos_x
    local middle_y = i32(self.pos_y - sar(self.height, 1))
    local middle_z = self.pos_z
    local world = s:with(game)
    world:spawn(at("shrapnl"), 34, 0, 1, 15, middle_x, middle_y, middle_z, 3, 150, 150)
    _ = s:end_with()
    game.set_emitter_color(game.create_emitter(8, self.pos_x, self.pos_y - sar(self.height, 1), self.pos_z, 16, 0), 50, 0, 80)
    game.set_emitter_color(game.create_emitter(8, self.pos_x, self.pos_y - sar(self.height, 1), self.pos_z, 16, 0), 10, 0, 30)
    return s:ret(game.create_emitter(9, self.pos_x, self.pos_y - sar(self.height, 1), self.pos_z, 8, 0))
end

-- Subroutine: the polygons of the model fly apart in 17 frames. s[-1]: how far the falling apart has gone.
function part.fall_to_pieces(self, s)
    local goes_on
    s:reserve(1)
    self:clear_sense_flags(65536)
    self.floor_found = 0
    -- Has no effect: it is set to 0 below before anything reads it.
    s[-1] = -250
    self:freeze_pose()
    s:wait(2)
    s[-1] = 0
    while true do
        goes_on = b2i(s[-1] < 250)
        if goes_on == 0 then
            break
        end
        local step = i32(s[-1] + 15)
        s[-1] = step
        -- Mode 0 scatters; the third number is not used in this mode.
        self:shatter_model(0, step, 666666)
        s:wait(1)
    end
    return s:ret(goes_on)
end
