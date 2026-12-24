-- Script PLANTM (OBJ) of the item PLANTM in PATHS.
-- A plant that catches the player: it changes between two animations by a pattern, and whoever touches it in the
-- dangerous one (7) is drawn into it and dies. Left over: nothing in the game loads or starts it.
-- param_b: which number of the level holds the pattern, 0 = number 31; param_c: length of the pattern, 0 = 16 bits.
-- object_a: the player. s[-3]: the pattern, s[-2]: its length, s[-1]: the animation before.
script("PLANTM", "OBJ", function(self, s)
    s:reserve(3)
    self:apply_character_defaults()
    self.collision_kind = 32 -- 0x20, like a pickup: touching it raises event.used
    self:replace_sense_flags(65536) -- 0x10000: the game runs its animation
    self.rot_z = 1024 -- a quarter turn
    self:set_anim(8)
    self.object_a = game.player
    s:wait(30)
    self:on_event(part.on_used, event.used)
    -- All plants look at the pattern in the same frame, a multiple of 10.
    s:wait(9 - imod(game.frame, 10))
    s:set_script_name("control")
    while true do
        if self.param_b == 0 then
            s[-3] = game.get_level_value(31)
        else
            s[-3] = game.get_level_value(self.param_b)
        end
        if self.param_c == 0 then
            s[-2] = 16
        else
            s[-2] = self.param_c
        end
        s[-1] = self.anim_id
        -- One bit for each half second: 1 = animation 8, harmless; 0 = animation 7, dangerous.
        if sar(s[-3], imod(idiv(game.frame, 15), s[-2])) & 1 ~= 0 then
            self:set_anim(8)
        else
            self:set_anim(7)
        end
        s:wait(5)
        if self.anim_id == 8 and s[-1] == 7 then
            self:play_sound(game.get_enemy_sound_bank(), 8)
        end
        s:wait(5)
    end
end)

-- Somebody touched it. s[-3]: who, s[-2]: result of loading the player's animation, 1 = it plays.
function part.on_used(self, s)
    local _
    s:reserve(3)
    -- Only the player, not when he is protected, riding or above it, and not while the plant is harmless.
    if s[-3] ~= self.object_a or game.invulnerable ~= 0 or self.object_a.mount ~= 0 or (self.anim_id == 8 or self.object_a.pos_y < self.pos_y) then
        self:on_event(part.on_used, event.used)
        return
    end
    self:pause_script("control")
    game.controls_locked = 1
    local player_actor = s:with(self.object_a)
    player_actor:set_anim(0)
    _ = s:end_with()
    self.object_a.move_speed = 0
    self.object_a.forward_speed = 0
    -- Set 13 of the player's animations are the deaths; number 0. Without it he does animation 15.
    _ = s:with(self.object_a)
    s:push(13, 0, 15)
    s:call(at("playovr"), 3)
    local anim_result = s.result
    _ = s.subject
    _ = s:end_with()
    s[-2] = anim_result
    if anim_result == 1 then
        game.debug_print("wait anim", self.object_a.anim_id, "fin", s[-2])
        self:set_anim(1)
        -- Until the animation is finished (3) he glides into the plant, by an eighth of what is left in each frame.
        while self.object_a.anim_status ~= 3 do
            self.object_a.pos_x = game.approach(self.object_a.pos_x, self.pos_x, 8)
            self.object_a.pos_y = game.approach(self.object_a.pos_y, self.pos_y, 8)
            self.object_a.pos_z = game.approach(self.object_a.pos_z, self.pos_z, 8)
            s:wait(1)
        end
        game.debug_print("wait end", self.object_a.anim_id)
        if s[-2] == 1 then
            game.unlock_player_anim_set(13)
        end
    end
    game.debug_print("end anim", self.object_a.anim_id)
    -- He is protected for a moment when he has come back to life: then the plant goes on.
    while game.invulnerable == 0 do
        s:wait(15)
    end
    s:wait(60)
    self:on_event(part.on_used, event.used)
    self:resume_script("control")
    game.debug_print("finpl", s[-2])
end
