-- Script dive (OBJ) of the item COMMON in MATT.
-- Blasto dives: his air runs down, and without air his health does, until he drowns. The script "surface" ends this one
-- when he comes up.
script("dive", "OBJ", function(self, s)
    -- Only one of them.
    if self:signal_script("dive") ~= 0 then
        return
    end
    s:set_script_name("dive")
    self:on_event("surface", event.at_water_surface)
    if game.level_ending ~= 0 then
        return
    end
    -- Cheat 256: no drowning.
    if game.test_cheat_flags(256) ~= 0 then
        return
    end
    -- 2000 is full and lasts 67 seconds.
    game.air = 2000
    while true do
        if game.air <= 0 then
            -- 25 health per frame; a full 6000 lasts 8 seconds. A bubble of air ends this.
            while self.health > 0 and game.air <= 0 do
                if game.invulnerable == 0 then
                    self.health = self.health - 25
                end
                s:wait(1)
            end
            if game.air <= 0 then
                break
            end
        else
            -- Flag 32: he is dying or leaving the level.
            if self.flags & 32 == 0 then
                game.show_air_bar()
                game.air = game.air - 1
            end
            s:wait(1)
        end
    end
    -- Animation 4 of the set for swimming: drowns.
    self:set_anim(4)
end)
