-- Script xenomtc (OBJ) of the item COMMON in MATT.
-- The shot of the xenomatic (weapon 5): where it comes down a small alien appears (the script Xwalker), made from one
-- of the PEAR models, which runs about and can press the switches XENSWCH. script_int_a: not 0 = the muzzle was inside
-- of a wall. script_short_a: frames left to fly. script_short_b: which model is there, 1 to 3, 0 = still loading.
-- object_a: the alien.
script("xenomtc", "OBJ", function(self, s)
    -- 4096: a spent shot, it does no damage.
    self.collision_kind = 4096
    self.width = 30
    self.height = 300
    self.depth = 30
    self.drag_x = 4096
    self.drag_y = 4096
    self.drag_z = 4096
    self.script_short_b = 0
    -- 0x20000: stays when the player is far away.
    self:replace_sense_flags(131072)
    -- Takes a model an enemy of the level has already. An invisible actor with it hangs on the shot, so that it stays
    -- loaded.
    if game.find_actor_by_model("PEAR1") ~= 0 then
        self:spawn_attached_actor("PEAR1", "hideIt", 27503)
        self.script_short_b = 1
    elseif game.find_actor_by_model("PEAR2") ~= 0 then
        self:spawn_attached_actor("PEAR2", "hideIt", 27503)
        self.script_short_b = 2
    elseif game.find_actor_by_model("PEAR3") == 0 then
        -- None is there: loads the first one.
        self:on_event(part.on_model_loaded, event.model_loaded)
        self:request_model("PEAR1", 0)
    else
        self:spawn_attached_actor("PEAR3", "hideIt", 27503)
        self.script_short_b = 3
    end
    if self.script_int_a ~= 0 then
        return s:jump(part.on_touched_wall)
    end
    self:attach_shadow()
    self.script_short_a = 15
    self:on_event(part.on_touched_wall, event.touched_wall)
    self:on_event(part.on_touched_wall, event.touched_ground)
    self.collision_mask = 4224
    -- Flies half a second at most.
    while true do
        local frames_left = self.script_short_a
        self.script_short_a = self.script_short_a - 1
        if frames_left == 0 then
            return s:jump(part.on_touched_wall)
        end
        self:update_shot_trail()
        s:wait(1)
    end
end)

-- It hit a wall or the ground, or its time is over: the alien comes out.
function part.on_touched_wall(self, s)
    local _
    self:stop_script("hit")
    s:set_script_name("hit")
    self:remove_trigger(event.touched_wall)
    self:remove_trigger(event.touched_ground)
    self.vel_x = 0
    self.vel_y = 0
    self.vel_z = 0
    self.forward_speed = 0
    s:wait(2)
    -- Waits for the model.
    while self.script_short_b == 0 do
        s:wait(2)
    end
    self:explode_shot()
    s:load_module_item("PATHS", "Xwalker", 1)
    self.object_a = 0
    local model_number = self.script_short_b
    if model_number ~= 1 then
        if model_number ~= 2 then
            if model_number == 3 then
                self.object_a = self:spawn_actor("PEAR3", "Xwalker")
            end
        else
            self.object_a = self:spawn_actor("PEAR2", "Xwalker")
        end
    else
        self.object_a = self:spawn_actor("PEAR1", "Xwalker")
    end
    if self.object_a ~= 0 then
        -- On the ground, a quarter of its size, from which it grows (spawned) while the light of a teleport is seen
        -- (tportin).
        self.object_a.pos_y = self.floor_y
        self.object_a.scale_x = 1024
        self.object_a.scale_y = 1024
        self.object_a.scale_z = 1024
        local alien = s:with(self.object_a)
        alien:spawn(at("spawned"))
        _ = s:end_with()
        alien = s:with(self.object_a)
        alien:spawn("tportin", 1)
        _ = s:end_with()
    end
    game.play_first_teleport_line()
    self:remove_self()
end

-- PEAR1 is there.
function part.on_model_loaded(self, s)
    self.script_short_b = 1
end
