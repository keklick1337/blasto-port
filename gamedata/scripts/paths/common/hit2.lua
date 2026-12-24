-- Script hit2 (OBJ) of the item COMMON in PATHS.
-- The same as "hit" for those from whom weak shots bounce off (reflect, RunOff and several bosses use it): only a
-- shot that hurts makes them stagger. After that the next four hits are only judged (bounce off or not), then it
-- begins anew.
-- s[-1], here and in the parts: who or what hit.
script("hit2", "OBJ", function(self, s)
    local shot_hurts
    s:reserve(1)
    s:push(s[-1])
    s:call(part.judge_shot, 1)
    shot_hurts = s.result
    if shot_hurts == 0 then
        s:wait(1)
        self:on_event(at("hit2"), event.hit)
    else
        s:push(s[-1])
        s:call(part.report_hurt, 1)
        self:spawn_sibling(part.stagger)
        s:wait(1)
        self:on_event(part.on_first_further_hit, event.hit)
    end
end)

-- The first of the four hits without staggering; each waits for the next one.
function part.on_first_further_hit(self, s)
    local shot_hurts
    s:reserve(1)
    s:push(s[-1])
    s:call(part.judge_shot, 1)
    shot_hurts = s.result
    if shot_hurts ~= 0 then
        s:push(s[-1])
        s:call(part.report_hurt, 1)
    end
    s:wait(1)
    self:on_event(part.on_second_further_hit, event.hit)
end

-- The second.
function part.on_second_further_hit(self, s)
    local shot_hurts
    s:reserve(1)
    s:push(s[-1])
    s:call(part.judge_shot, 1)
    shot_hurts = s.result
    if shot_hurts ~= 0 then
        s:push(s[-1])
        s:call(part.report_hurt, 1)
    end
    s:wait(1)
    self:on_event(part.on_third_further_hit, event.hit)
end

-- The third.
function part.on_third_further_hit(self, s)
    local shot_hurts
    s:reserve(1)
    s:push(s[-1])
    s:call(part.judge_shot, 1)
    shot_hurts = s.result
    if shot_hurts ~= 0 then
        s:push(s[-1])
        s:call(part.report_hurt, 1)
    end
    s:wait(1)
    self:on_event(part.on_last_further_hit, event.hit)
end

-- The fourth: the next hit that hurts makes him stagger again.
function part.on_last_further_hit(self, s)
    local shot_hurts
    s:reserve(1)
    s:push(s[-1])
    s:call(part.judge_shot, 1)
    shot_hurts = s.result
    if shot_hurts ~= 0 then
        s:push(s[-1])
        s:call(part.report_hurt, 1)
    end
    s:wait(1)
    self:on_event(at("hit2"), event.hit)
end

-- Does it hurt? Gives 1, or 0 when it is no shot or bounces off: the rapid gun (2) and the pistol (1) without a
-- charge. A shot that bounces off gets the event "deflected" and makes a sound that is a little higher or lower each
-- time.
-- Argument s[-2]: who or what hit. s[-1]: pitch of the sound.
function part.judge_shot(self, s)
    local shot, previous_object_a, is_shot, pitch_change
    s:reserve(2)
    previous_object_a = self.object_a
    self.object_a = s[-2]
    is_shot = self.object_a.collision_kind & 4612 ~= 0 -- the kinds of shots and blasts, see hit
    s:hold(previous_object_a)
    if not is_shot then
        self.object_a = s:take()
        return s:ret(0)
    end
    -- shot_code: the weapon in the lowest byte, the charge of the pistol in the next one.
    if self.object_a.shot_code & 255 ~= 2 and (self.object_a.shot_code & 255 ~= 1 or self.object_a.shot_code & 65280 ~= 0) then
        self.object_a = s:take()
        return s:ret(1)
    end
    shot = s:with(self.object_a)
    shot:raise_event(30) -- deflected
    shot = s:end_with()
    self.object_a = s:take()
    s[-1] = game.get_sound_pitch("bl01", 33, -1) -- -1: the usual one
    pitch_change = i32(game.random(15) - 7)
    s[-1] = s[-1] + pitch_change
    game.slide_sound_pitch("bl01", 33, s[-1], 0, 2)
    self:play_sound("bl01", 33)
    return s:ret(0)
end

-- Tells the other scripts of this enemy that something hurt him and where it was (event script_40; TANK and EYEBOTB
-- wait for it). Argument s[-1]: the shot.
function part.report_hurt(self, s)
    local shot, previous_object_a
    s:reserve(1)
    previous_object_a = self.object_a
    self.object_a = s[-1]
    shot = s[-1]
    self:raise_event(event.script_40, self.object_a.pos_x, self.object_a.pos_y, self.object_a.pos_z)
    self.object_a = previous_object_a
    return s:ret(shot)
end

-- Staggers and stops for a moment what he does ("control"), unless he does so already. The same as in "hit".
function part.stagger(self, s)
    local usual_collision_mask
    if self.health > 0 then
        if self:signal_script("hit") == 0 then
            self:stop_script("hit")
            s:set_script_name("hit")
            self:pause_script("control")
            usual_collision_mask = self.collision_mask
            self.collision_mask = self.collision_mask | 3 -- walls and floors stop him
            s:hold(usual_collision_mask)
            self:push_anim()
            self:set_anim(14)
            s:wait(10)
            self:wait_anim_finished()
            self:pop_anim()
            self.collision_mask = s:take()
            self:resume_script("control")
        end
    end
end
