-- Script RunOff (OBJ) of the item COMMON in PATHS.
-- What an enemy does between its shots so that it does not only stand there: dodges, walks, runs away or lets shots
-- bounce off for a while. homein and shoot start it with spawn_child and wait for its signal at the end.
script("RunOff", "OBJ", function(self, s)
    -- s[-3]: which move, see below; -1 = any of 0 to 5, -2 = one of the two dodges. s[-2]: yaw to run to.
    -- s[-1]: the move that was chosen.
    s:reserve(3)
    -- Walls count (bit 1) as long as it moves.
    self.collision_mask = self.collision_mask | 1
    if s[-3] ~= -1 then
        if s[-3] ~= -2 then
            s[-1] = s[-3]
        else
            s[-1] = game.random(2)
        end
    else
        s[-1] = game.random(6)
    end
    local move = s[-1]
    if move == 0 then
        -- Dodge to one side.
        self:set_anim(8)
        self:wait_anim_finished()
    elseif move == 1 then
        -- Dodge to the other side.
        self:set_anim(9)
        self:wait_anim_finished()
    elseif move == 2 then
        -- Stand still.
        self:set_anim(0)
        self:wait_anim_finished()
    elseif move == 3 then
        -- The same again.
        self:set_anim(0)
        self:wait_anim_finished()
    elseif move == 4 then
        -- Walk.
        self:set_anim(11)
        self:wait_anim_finished()
    elseif move == 5 then
        -- Run.
        self:set_anim(16)
        self:wait_anim_finished()
    elseif move == 6 then
        -- Turn round (2048 = half a turn) and run away.
        s[-2] = self.rot_y + 2048 & 4095
        self:turn_to_yaw(s[-2])
        self:set_anim(16)
        self:wait_anim_finished()
    elseif move == 7 then
        -- Three seconds behind its armour: with actor flag 1 weak shots bounce off; hit2 takes the hits.
        self:remove_trigger(event.hit)
        self:set_actor_flags(self:get_actor_flags() | 1)
        self:on_event("hit2", event.hit)
        self:set_anim(10)
        s:wait(90)
        self:set_actor_flags(-2 & self:get_actor_flags())
        self:remove_trigger(event.hit)
        self:on_event(at("hit"), event.hit)
    end
    self.collision_mask = self.collision_mask & -2
    s:signal_parent_script()
end)
