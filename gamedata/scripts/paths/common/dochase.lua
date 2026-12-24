-- Script DoChase (OBJ) of the item COMMON in PATHS.
-- The enemy has noticed Blasto: stops idling and attacks. Runs on seeing him, on having him near, and on the call of
-- another enemy (hear). It never ends by itself; GoHome stops it when Blasto has gone far away.
-- From the placement: param_a how he attacks (see the end), param_c the group he belongs to; a negative one means
-- that he calls the others of the group first. script_short_a: 1 = idles, 2 = attacks, 5 = goes home.
-- s[-1]: distance to a way point, not used by the command that gets it. s[-2], s[-3]: step of the way.
script("DoChase", "OBJ", function(self, s)
    s:reserve(3)
    if game.invisible ~= 0 and self.sense_results & 1 ~= 0 or game.scripts_blocked ~= 0 then
        -- Has not seen anything: clears 0x303, "sees" and "near" and their opposites, so it is asked again.
        self.sense_results = self.sense_results & -772
        return
    end
    if self.script_short_a == 2 then
        return
    end
    self:stop_script("control")
    s:set_script_name("control")
    self.script_short_a = 2
    self:spawn_sibling(at("GoHome"))
    self.collision_mask = self.collision_mask | 1 -- walls stop him
    self.collision_interval = 0 -- checked in every tick
    s:wait(2)
    self.collision_interval = 0
    self:set_turn_divisor(6)
    self:clear_sense_flags(3) -- need not look for Blasto any more
    if self.param_c < 0 then
        -- Goes along the steps of his way with action 254 and calls the others there.
        s[-2] = 0
        while true do
            local step = self:find_waypoint_with_action(s[-2], 254)
            s[-2] = step
            if step >= 8 then
                break
            end
            self:turn_to_waypoint(s[-2])
            self:set_anim(16) -- runs
            s[-1] = self:distance_squared_to_waypoint(s[-2])
            self:wait_near_waypoint(s[-2], s[-1])
            s[-2] = s[-2] + 1
        end
        s[-2] = math.abs(imod(self.param_c, 100)) -- the group of the others
        game.broadcast_message(s[-2], 1431259219) -- the letters "SHOU", see hear
        self:turn_to_player()
        self:set_anim(7) -- shouts
        self:wait_anim_finished()
    end
    -- The steps with action 253 lead to where he fights. They are left out when Blasto is far from them.
    s[-3] = 0
    while true do
        local step = self:find_next_waypoint_with_action(s[-3], 253)
        s[-3] = step
        if step >= 8 then
            break
        end
        self:turn_to_waypoint(s[-3])
        self:set_anim(16)
        s[-1] = self:distance_squared_to_waypoint(s[-3])
        self:wait_near_waypoint(s[-3], s[-1])
        s[-3] = s[-3] + 1
    end
    -- The attacks. Most get two animations: 5 and 12 raise and fire the first weapon, 6 and 13 the second.
    local attack = self.param_a
    if attack == 0 then -- follows him and shoots
        s:push(5, 12, game.player)
        s:call(at("homein"), 3)
    elseif attack == 1 then
        s:push(6, 13, game.player)
        s:call(at("homein"), 3)
    elseif attack == 2 then -- shoots from where he stands
        s:push(5, 12)
        s:call(at("shoot"), 2)
    elseif attack == 12 then
        s:push(6, 13)
        s:call(at("shoot"), 2)
    elseif attack == 3 then -- hops out of cover to shoot; 1 and 0: to which side
        s:push(1)
        s:call(at("hopleft"), 1)
    elseif attack == 4 then
        s:push(0)
        s:call(at("hopleft"), 1)
    elseif attack == 8 then -- shoots and sidesteps in turn
        s:push(5, 12)
        s:call(at("toside"), 2)
    elseif attack == 13 then
        s:push(6, 13)
        s:call(at("toside"), 2)
    elseif attack == 9 then -- does nothing, "wpshoot" is empty
        s.result = attack
        s:call(at("wpshoot"))
    elseif attack ~= 10 then
        if attack == 15 then -- bites: swims at him
            s:push(5, 12)
            s:call(at("fishin"), 2)
        elseif attack == 16 then
            s:push(6, 13)
            s:call(at("fishin"), 2)
        elseif attack ~= 7 then
            s:push(5, 12, game.player)
            s:call(at("homein"), 3)
        else -- 7: shoots and swims aside in turn
            s:push(6, 13)
            s:call(at("swimjmp"), 2)
        end
    else -- 10: flies from place to place around him
        s:call(at("plyrwp"))
    end
end)
