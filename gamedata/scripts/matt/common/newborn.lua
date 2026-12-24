-- Script newborn (OBJ) of the item COMMON in MATT.
-- On the player when he comes back to life: he flickers for about a second and cannot be hurt meanwhile.
-- Started when the skull is gone. s[-2]: the health that is kept. s[-1]: frames left.
script("newborn", "OBJ", function(self, s)
    local _
    s:reserve(2)
    -- 2 = after coming back; 1 would be god mode or a shield.
    game.invulnerable = 2
    if self.gun ~= 0 then
        self.gun.hidden = 0
    end
    s[-2] = self.health
    s[-1] = 35
    game.controls_locked = 0
    -- Cheat "small player": a quarter of the size.
    if game.test_cheat_flags(1) ~= 0 then
        self.scale_x = 1024
        self.scale_y = 1024
        self.scale_z = 1024
    end
    -- He has won the laser: gives it back to him.
    if game.test_cheat_flags(8192) ~= 0 then
        self:collect_powerup(4)
    end
    -- Ends the script that lets him run out of air.
    self:spawn("surface")
    -- Clears 0x20 (dying), 0x2000 (comes back from death) and 0x8000 (guns of enemies fail near him).
    self.flags = self.flags & -40993
    if self.gun ~= 0 then
        self.gun.hidden = 0
    end
    if self.jetpack ~= 0 then
        -- 32 is event.jetpack_refueled: a full tank.
        local jetpack = s:with(self.jetpack)
        jetpack:raise_event(32)
        _ = s:end_with()
    end
    s:set_script_name("newborn")
    s:wait(1)
    while true do
        local frames_left = s[-1]
        s[-1] = s[-1] - 1
        if frames_left == 0 then
            break
        end
        -- Undoes every loss of health, but what he picks up meanwhile counts.
        self.health = s[-2]
        game.apply_pending_health()
        s[-2] = self.health
        -- A signal ends it early.
        if s:take_signal() ~= 0 then
            break
        end
        -- Two frames seen, two not.
        self.hidden = sar(s[-1], 1) & 1
        s:wait(1)
    end
    game.invulnerable = 0
    self.hidden = 0
end)
