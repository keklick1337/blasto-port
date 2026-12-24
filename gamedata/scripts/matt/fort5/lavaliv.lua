-- Script lavaLiv (OBJ) of the item FORT5 in MATT.
-- Runs on the player when BROBOT puts him into the second hall: for six seconds nothing can hurt him, and he blinks.
script("lavaLiv", "OBJ", function(self, s)
    local ticks_left
    s:reserve(2)
    -- 2: as after a new life, not the shield of a power-up (1).
    game.invulnerable = 2
    -- s[-2]: the health he keeps, s[-1]: ticks left.
    s[-2] = self.health
    s[-1] = 180
    s:set_script_name("newborn")
    s:wait(1)
    while true do
        ticks_left = s[-1]
        s[-1] = s[-1] - 1
        if ticks_left == 0 then
            break
        end
        -- Health he picks up counts all the same.
        self.health = s[-2]
        game.apply_pending_health()
        s[-2] = self.health
        -- A signal to "newborn" ends it early.
        if s:take_signal() ~= 0 then
            break
        end
        -- Two ticks seen, two ticks hidden.
        self.hidden = sar(s[-1], 1) & 1
        s:wait(1)
    end
    game.invulnerable = 0
    self.hidden = 0
end)
