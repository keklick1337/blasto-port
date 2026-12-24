-- Script plyrwp (OBJ) of the item COMMON in PATHS.
-- A way to fight for flying enemies, chosen by param_a = 10 (DoChase): flies around the player from one place to the
-- next, in front of him, beside him and behind him, and shoots on the way. Goes on for ever.
script("plyrwp", "OBJ", function(self, s)
    -- s[-1], s[-2]: not used.
    s:reserve(2)
    self:set_turn_divisor(4)
    self:turn_to_player()
    -- script_short_b: step of the path, 0 here.
    self.script_short_b = 0
    while true do
        -- toplayr: x, y, z of the place in the player's own axes (y grows downwards), then the ticks the way may take.
        s:push(0, -1000, 2000, 45)
        s:call(at("toplayr"), 4)
        -- Animation 13: shoot.
        self:set_anim(13)
        self:wait_anim_finished()
        -- Animations 9 and 8: dodge to the one and to the other side.
        self:set_anim(9)
        s:push(-1200, -600, 2000, 15)
        s:call(at("toplayr"), 4)
        self:set_anim(13)
        self:wait_anim_finished()
        self:set_anim(8)
        s:push(1200, -600, 2000, 15)
        s:call(at("toplayr"), 4)
        self:set_anim(13)
        self:wait_anim_finished()
        self:set_anim(13)
        self:wait_anim_finished()
        self:set_anim(0)
        -- To two places behind him (z = -2000), without shooting.
        s:push(-2000, -1200, -2000, 45)
        s:call(at("toplayr"), 4)
        s:push(2000, -1200, -2000, 45)
        s:call(at("toplayr"), 4)
    end
end)
