-- Script shield (OBJ) of the item DESERT1 in MATT.
-- Runs on the player during the scene of a falling boulder (BIGROCK): for four seconds nothing can hurt him. It calls
-- itself "newborn" like the protection after a new life, so it can be ended early by the same signal.
-- s[-2]: his health, s[-1]: ticks left.
script("shield", "OBJ", function(self, s)
    s:reserve(2)
    game.invulnerable = 2
    s[-2] = self.health
    s[-1] = 120
    s:set_script_name("newborn")
    s:wait(1)
    while true do
        local ticks_left = s[-1]
        s[-1] = s[-1] - 1
        if ticks_left == 0 then
            break
        end
        -- Takes back every loss; health he picks up meanwhile counts.
        self.health = s[-2]
        game.apply_pending_health()
        s[-2] = self.health
        if s:take_signal() ~= 0 then
            break
        end
        s:wait(1)
    end
    game.invulnerable = 0
    self.hidden = 0
end)
