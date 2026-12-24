-- Script hit (OBJ) of the item COMMON in PATHS.
-- An enemy was touched or shot: he staggers and stops for a moment what he does ("control"). Then the next four hits
-- change nothing, and only the one after them makes him stagger again: so he cannot be held up for ever.
-- s[-1]: who or what hit him.
script("hit", "OBJ", function(self, s)
    local previous_object_a, is_shot, usual_collision_mask
    s:reserve(1)
    previous_object_a = self.object_a
    self.object_a = s[-1]
    -- 0x1204: a shot of the player (4), a blast (0x200), or flames, ice and other special shots (0x1000).
    is_shot = self.object_a.collision_kind & 4612 ~= 0
    s:hold(previous_object_a)
    if not is_shot then
        self:on_event(at("hit"), event.hit)
        self.object_a = s:take()
        return
    end
    self.object_a = s:take()
    if self.health > 0 then
        if self:signal_script("hit") == 0 then -- does not stagger already
            self:stop_script("hit")
            s:set_script_name("hit")
            self:pause_script("control")
            usual_collision_mask = self.collision_mask
            self.collision_mask = self.collision_mask | 3 -- walls and floors stop him
            s:hold(usual_collision_mask)
            self:push_anim()
            self:set_anim(14) -- staggers
            s:wait(10)
            self:wait_anim_finished()
            self:pop_anim()
            self.collision_mask = s:take()
            self:resume_script("control")
        end
        self:on_event(part.ignore_first_hit, event.hit)
    end
end)

-- The four hits that change nothing; each waits for the next one.
function part.ignore_first_hit(self, s)
    self:on_event(part.ignore_second_hit, event.hit)
end

-- See above.
function part.ignore_second_hit(self, s)
    self:on_event(part.ignore_third_hit, event.hit)
end

-- See above.
function part.ignore_third_hit(self, s)
    self:on_event(part.ignore_last_hit, event.hit)
end

-- The last of the four: the hit after this one makes him stagger again.
function part.ignore_last_hit(self, s)
    self:on_event(at("hit"), event.hit)
end
