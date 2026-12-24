-- Script PWREVIL (OBJ) of the item FORT1 in MATT.
-- A pickup that only Evil Blasto (BLAS667) can take. The letter in the model's name tells what it is: PUZ666 makes him
-- invisible, PUHS666 gives him heat seekers, PUCS666 the freezer. They appear around his place while he lives.
script("PWREVIL", "OBJ", function(self, s)
    self.hidden = 1
    s:call(part.vanish_if_boss_dead)
    -- Mode 2 only asks what kind it is: 4 heat seeker, 6 freezer. For these two the gun's model is loaded first, so
    -- that he has it at once when he takes the pickup.
    local kind = self:collect_powerup(2)
    if kind == 4 then
        self:on_event(part.on_heat_gun_loaded, event.model_loaded)
        self:request_model("HEAT", 1)
    elseif kind ~= 6 then
        self:spawn(part.appear)
    else
        self:on_event(part.on_freeze_gun_loaded, event.model_loaded)
        self:request_model("FREEZE", 1)
    end
end)

-- The gun hangs on the pickup unseen, which keeps its model in memory. 7300455 is the name "geo" of this attachment.
function part.on_heat_gun_loaded(self, s)
    self:spawn_attached_actor("HEAT", "hideIt", 7300455)
    self:spawn(part.appear)
end

-- The same for the freezer.
function part.on_freeze_gun_loaded(self, s)
    self:spawn_attached_actor("FREEZE", "hideIt", 7300455)
    self:spawn(part.appear)
end

-- The pickup is beamed in, begins to turn and can be taken from now on.
function part.appear(self, s)
    self.hidden = 0
    self:spawn(part.spin)
    self:spawn("tportin", 0)
    self:attach_shadow()
    self.no_object_collision = 1
    self.width = 200
    self.height = 200
    self.depth = 200
    -- 130 = floor (2) and 0x80, for two ticks only.
    self.collision_mask = 130
    -- 666: free to be taken. find_nearest_special_powerup looks for it, and BLAS667 watches it on his way here.
    self.shot_code = 666
    s:wait(2)
    self.collision_mask = 0
    self.collision_kind = 64
    self.drag_x = 0
    self.drag_y = 0
    self.drag_z = 0
    self.gravity = 0
    self.pos_y = self.pos_y - 200
    self:on_event(part.on_hit, event.hit)
end

-- Removes the pickup for good once Evil Blasto is dead (shared value 666DEAD). Called at the start, and again by every
-- change of a shared value.
function part.vanish_if_boss_dead(self, s)
    s:reserve(1)
    local found
    -- s[-1]: the shared value.
    found, s[-1] = self:get_shared_value("666DEAD", 0)
    local boss_dead = b2i(found ~= 0 and s[-1] ~= 0)
    if boss_dead == 0 then
        self:on_event(part.vanish_if_boss_dead, event.shared_value_changed)
        return s:ret(boss_dead)
    end
    self:remove_self_with_respawn(-1)
    return s:ret(-1)
end

-- Somebody touches it, s[-1] and then object_a tell who. It is taken only by Evil Blasto (his script_int_c is 666, he
-- is of the kind 2, enemy), and only when he was on his way to this very pickup (his object_a).
function part.on_hit(self, s)
    s:reserve(1)
    self.object_a = s[-1]
    if s[-1] ~= 0 then
        local is_him = self.object_a ~= 0 and self.object_a.script_int_c == 666 and self.object_a.collision_kind == 2
        local his_target = self.object_a.object_a
        local wants_this = his_target == self:get_self()
        if is_him and wants_this then
            -- Event 30 starts on_pickup_taken in BLAS667, which finds the kind of the pickup in his shot_code.
            local evil_blasto = s:with(self.object_a)
            evil_blasto:raise_event(30)
            local _ = s:end_with()
            self.object_a.shot_code = self:collect_powerup(1)
            self.shot_code = 0
            -- script_short_b counts the ticks: 10 to rise, spinning ...
            self.script_short_b = 0
            while true do
                local still_rising = b2i(self.script_short_b < 10)
                self.script_short_b = self.script_short_b + 1
                if still_rising == 0 then
                    break
                end
                self.pos_y = self.pos_y - 100
                self.rot_y = self.rot_y + 250
                s:wait(1)
            end
            -- ... sparks, and 7 more to shrink to an eighth (4096 is the full size).
            game.create_emitter(1, self.pos_x, self.pos_y - 200, self.pos_z, 30, 0)
            self.pos_y = self.pos_y - 100
            while true do
                local still_shrinking = b2i(self.script_short_b < 18)
                self.script_short_b = self.script_short_b + 1
                if still_shrinking == 0 then
                    break
                end
                self.scale_x = self.scale_x - 512
                self.scale_y = self.scale_y - 512
                self.scale_z = self.scale_z - 512
                self.rot_y = self.rot_y + 300
                s:wait(1)
            end
            self:remove_self_with_respawn(-1)
            return
        end
    end
    -- Somebody else: wait for the next one.
    s:wait(5)
    self:on_event(part.on_hit, event.hit)
end

-- Turns the pickup for as long as it is there.
function part.spin(self, s)
    while true do
        self.rot_y = self.rot_y - 50
        s:wait(1)
    end
end
