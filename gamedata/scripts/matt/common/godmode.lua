-- Script godmode (OBJ) of the item COMMON in MATT.
-- The shield from a pickup: the player glows golden and nothing hurts him for 1000 frames (33 seconds); in the last
-- two seconds he blinks. A signal to "godmode" ends it early.
-- s[-2]: the health to hold, s[-1]: frames left.
script("godmode", "OBJ", function(self, s)
    s:reserve(2)
    -- It takes the place of an earlier shield, of the invisibility and of the protection after a new start.
    self:stop_script("godmode")
    self:stop_script("godShit")
    self:stop_script("casper")
    self:stop_script("newborn")
    -- A head that a saucer has pumped up shrinks again.
    self:stop_script("pumpHed")
    self:spawn(at("getHead", "shrink_back"))
    game.invisible = 0
    s[-2] = self.health
    s[-1] = 1000
    self:set_vertex_tint(1, 0, 150, 150, 50, 240)
    s:set_script_name("godmode")
    s:wait(1)
    game.invulnerable = 1
    self.hidden = 0
    while true do
        local frames_left = s[-1]
        s[-1] = s[-1] - 1
        if frames_left == 0 then
            break
        end
        if s:take_signal() ~= 0 then
            break
        end
        -- Takes back every loss of health; what he collects counts.
        self.health = s[-2]
        game.apply_pending_health()
        s[-2] = self.health
        if s[-1] == 60 then
            self:spawn(part.godshit)
        end
        s:wait(1)
    end
    self:stop_script("godShit")
    self:set_vertex_tint(0, 0, 100, 100, 100, 240)
    game.invulnerable = 0
    s:wait(1)
    self:set_vertex_tint(2, 0, 100, 100, 100, 240)
end)

-- The last 60 frames: the colour goes on and off in every frame as a warning.
function part.godshit(self, s)
    s:set_script_name("godShit")
    while true do
        self:set_vertex_tint(game.game_time & 1, 0, 150, 150, 50, 240)
        s:wait(1)
    end
end
