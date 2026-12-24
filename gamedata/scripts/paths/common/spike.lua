-- Script SPIKE (TAGGED) of the item COMMON in PATHS.
-- A floor of spikes: whoever drops onto it slowly loses health, whoever falls onto it fast gets an animation of dying.
-- No level uses it; only the list of names in one model (TRIGOBJ) mentions it.
script("SPIKE", "TAGGED", function(self, s)
    local _
    self.object_a = game.player
    _ = s:with(self.object_a)
    -- Set 13, number 4: an animation of dying, asked for in advance.
    game.select_player_anim_set(13, 4)
    _ = s:end_with()
    self:on_event(part.on_message_received, event.message_received)
end)

-- The floor was touched, shot or stood on.
function part.on_message_received(self, s)
    local _
    -- s[-3]: 1 = the player is above it. s[-1]: the part of the floor. s[-2]: not used.
    s:reserve(3)
    s[-3] = 0
    while true do
        -- script_int_a: kind of the message, vector_a: the place on the floor.
        local received
        received, self.script_int_a, s[-1], self.vector_a_x, self.vector_a_y, self.vector_a_z = s:receive_message()
        if received == 0 then
            break
        end
        -- 64: a player is above the floor.
        if self.script_int_a == 64 then
            s[-3] = 1
        end
    end
    if s[-3] == 0 then
        self:on_event(part.on_message_received, event.message_received)
        return
    end
    _ = s:with(self.object_a)
    game.select_player_anim_set(13, 4)
    _ = s:end_with()
    self.object_a = game.player
    -- Until he is down at the height of the floor (y grows downwards).
    while self.object_a.pos_y < self.vector_a_y do
        s:wait(1)
    end
    game.debug_print("inv", game.invulnerable)
    if game.controls_locked == 0 and game.invulnerable == 0 then
        if self.object_a.vel_y <= 30 then
            local player = s:with(self.object_a)
            player:damage_self(30)
            _ = s:end_with()
        else
            -- The fall takes no health here, only the animation is played.
            _ = s:with(self.object_a)
            game.select_player_anim_set(13, 4)
            _ = s:end_with()
            _ = s:with(self.object_a)
            s:push(13, 4)
            local load_result
            load_result = s.subject:wait_use_anim_set(s[-2], s[-1])
            _ = s.subject
            s:pop(2)
            _ = s:end_with()
            if load_result >= 0 then
                local player = s:with(self.object_a)
                player:restart_anim(4)
                _ = s:end_with()
            else
                -- The set could not be used: animation 15 of the present one.
                local player = s:with(self.object_a)
                player:restart_anim(15)
                _ = s:end_with()
            end
        end
    end
    self:on_event(part.on_message_received, event.message_received)
end
