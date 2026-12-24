-- Script stopMov (OBJ) of the item COMMON in MATT.
-- On the player: lets him stand still for one animation and frees animation set 10 (idling) afterwards. No script of
-- the game uses it. s[-2]: number of the animation. s[-1]: frames waited for it.
script("stopMov", "OBJ", function(self, s)
    s:reserve(2)
    self:stop_script("stopMov")
    s:set_script_name("stopMov")
    s[-1] = 0
    -- Waits up to 2 seconds until the animation plays.
    while true do
        local other_anim_plays = self.anim_id ~= s[-2]
        local still_in_time = b2i(s[-1] < 60)
        s[-1] = s[-1] + 1
        if not other_anim_plays or still_in_time == 0 then
            break
        end
        s:wait(1)
    end
    -- It never came.
    if s[-1] >= 60 then
        return
    end
    self.vel_x = 0
    self.vel_y = 0
    self.vel_z = 0
    self.forward_speed = 0
    self:wait_anim_finished()
    game.unlock_player_anim_set(10)
end)
