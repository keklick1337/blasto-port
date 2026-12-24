-- Takes the place of the game's script "dive", which runs on the player from the moment he gets below the surface:
-- it counts the air down, and without air he drowns. Here only every third frame costs air.
local FRAMES_PER_AIR = 3
local FULL = 2000        -- as in the original: a full bar
local DROWNING = 25      -- health lost in each frame without air

script("dive", "OBJ", function(self, s)
    s:reserve(1)         -- s[-1] counts frames; a local variable would not live through a wait
    if self:signal_script("dive") ~= 0 then return end  -- it is running already
    s:set_script_name("dive")
    self:on_event("surface", event.at_water_surface)
    if game.level_ending ~= 0 or game.test_cheat_flags(256) ~= 0 then return end
    game.air = FULL

    while game.air > 0 or self.health > 0 do
        if game.air > 0 then
            if self.flags & 32 == 0 then  -- not while he is dying or leaving
                game.show_air_bar()
                s[-1] = s[-1] + 1
                if s[-1] >= FRAMES_PER_AIR then
                    s[-1] = 0
                    game.air = game.air - 1
                end
            end
        elseif game.invulnerable == 0 then
            self.health = self.health - DROWNING
        end
        s:wait(1)
    end
    self:set_anim(4)
end)
