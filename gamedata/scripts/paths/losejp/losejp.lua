-- Script losejp (OBJ) of the item LOSEJP in PATHS.
-- Takes the jetpack off the player when he comes to FORT1. The level starts it on the player.
script("losejp", "OBJ", function(self, s)
    s:reserve(1)
    if self.jetpack ~= 0 then
        s:call(part.take_off_jetpack)
    end
end)

-- Waits until he stands free, plays the animation (set 10 number 2 of the player) and lets the jetpack go.
-- s[-1]: whether the animation could be loaded.
function part.take_off_jetpack(self, s)
    local _
    s:reserve(1)
    local result = self.jetpack
    if result ~= 0 then
        -- It runs already.
        local already_running = self:signal_script("losejp7")
        if already_running ~= 0 then
            return s:ret(already_running)
        end
        s:set_script_name("losejp7")
        game.select_player_anim_set(10, 2)
        -- On a floor, walking (movement_mode 0), with nothing before him or at his sides (contact_flags 0x7800).
        while b2i(self.ground_triangle == 0) | (b2i(game.movement_mode ~= 0) | self.contact_flags & 30720) ~= 0 do
            s:wait(1)
        end
        self.jetpack.script_short_b = 0 -- no fuel left
        if game.controls_locked == 0 then
            game.controls_locked = 1
            self:spawn_sibling(part.lockpl)
            s:wait(1)
            game.select_player_anim_set(10, 2)
            local anims_ready
            anims_ready = self:wait_use_anim_set(10, 2)
            s[-1] = anims_ready
            if anims_ready > 0 then
                game.play_event_line(63, game.get_player_yaw()) -- a line about the loss
                self:restart_anim(2)
                if self.jetpack ~= 0 then
                    local jetpack = s:with(self.jetpack)
                    jetpack:raise_event(30) -- event.deflected: it switches itself off
                    _ = s:end_with()
                end
                self:wait_anim_finished()
                game.unlock_player_anim_set(10)
                -- Back to the usual animations: set 0, number 0.
                s:push(0, 0, 0)
                s:call(at("playovr"), 3)
                self:restart_anim(0)
            end
            self:stop_script("lockpl")
            game.controls_locked = 0
            game.clear_safe_positions()
            -- Written in any case, not only when the loading failed.
            game.debug_print("jp remove ", "anim FAILED", " load!!")
        end
        -- Without the animation, or if it is still there.
        if self.jetpack ~= 0 then
            local jetpack = s:with(self.jetpack)
            jetpack:raise_event(30)
            _ = s:end_with()
        end
        game.movement_mode = 0
        game.debug_print("remove JP Fin")
        result = 0
    end
    return s:ret(result)
end

-- Holds the player on his place while the animation plays. s[-3], s[-2], s[-1]: the place.
function part.lockpl(self, s)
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
