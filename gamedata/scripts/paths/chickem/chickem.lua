-- Script CHICKEM (OBJ) of the item CHICKEM in PATHS.
-- The chicken that babe 16 of DESRTANT becomes when the spell of the ant wizard succeeds ("ANTWIZM"). It waits hidden,
-- takes her place, flies its way to the end and disappears. The babe counts as saved.
-- script_int_a: number of the shared value CHICKEN to wait for, script_int_b: 1 = hidden at first,
-- param_b: height of the flight, script_short_b: step of its way, counted by "DoIdle", object_c: the babe.
script("CHICKEM", "OBJ", function(self, s)
    game.debug_print("CHICKEN")
    self.gravity = 0
    self.hidden = self.script_int_b
    self:on_event(part.on_deflected, event.deflected)
    self:on_event(part.appear_as_chicken, event.script_31)
    s:call(part.wait_for_spell)
end)

-- Runs at the start and after each change of a shared value until CHICKEN is not 0. s[-1]: CHICKEN, which is also how
-- many frames it still waits; the wizard sets 1.
function part.wait_for_spell(self, s)
    local found
    s:reserve(1)
    found, s[-1] = self:get_shared_value("CHICKEN", self.script_int_a)
    if found == 0 then
        s[-1] = 0
    end
    local result = s[-1]
    if result == 0 then
        self:on_event(part.wait_for_spell, event.shared_value_changed)
    else
        s:wait(s[-1])
        game.debug_print("chicken", "start")
        s:call(part.appear_as_chicken)
        result = s.result
    end
    return s:ret(result)
end

-- Takes the place of the babe and flies off. s[-1]: the billboard.
function part.appear_as_chicken(self, s)
    local found, _
    s:reserve(1)
    self.creator = game.player -- with a creator "setupAI" lets it appear without the effect of a teleport
    s:call(at("setupAI"))
    found, self.script_short_a = self:get_shared_value("CHICKEN", self.script_int_a)
    if found ~= 0 then
        game.debug_print("switched on")
    else
        game.debug_print("signaled on")
    end
    -- "chiklet" opens the secret floor to FORT1 for 30 seconds if he came to DESRTANT by the secret way of SPORT2.
    local player_actor = s:with(self.creator)
    player_actor:spawn("chiklet")
    _ = s:end_with()
    self:set_sense_flags(1114128) -- 0x110010: turns to its target, runs the animation, hovers
    self.collision_mask = self.collision_mask | 2
    local babe = game.find_actor_by_model("BABESPT")
    self.object_c = babe
    if babe == 0 then
        game.debug_print("NO babe")
    else
        game.debug_print("found babe")
        -- A flash (type 8) at the middle of her body, and the chicken stands where she stood.
        s[-1] = self:create_billboard(8, self.object_c.pos_x, self.object_c.pos_y - idiv(self.object_c.height, 2) + self.object_c.bottom_offset, self.object_c.pos_z, 0)
        game.set_billboard_size(s[-1], 100)
        self.pos_x = self.object_c.pos_x
        self.pos_y = self.object_c.pos_y
        self.pos_z = self.object_c.pos_z
        if self.object_c.param_c ~= 0 then
            game.set_babe_saved(self.object_c.param_c, 1)
        end
        local babe_subject = s:with(self.object_c)
        babe_subject:remove_self()
        _ = s:end_with()
    end
    self.hidden = 0
    self.script_short_a = 0
    self:spawn_sibling(at("DoIdle"))
    self:spawn_sibling(at("hoverfl"), 1, idiv(self.param_b, 10))
    -- An index from 8 on gives the action of a step: 17 marks the end of the way.
    while self:get_waypoint_id(self.script_short_b + 8) ~= 17 do
        self.forward_speed = -20
        s:wait(4)
    end
    return s:jump(part.on_deflected)
end

-- At the end of the way, or on the event: gone for good.
function part.on_deflected(self, s)
    game.debug_print("CHICKEN", "DIE!!")
    self:set_respawn_delay(-1)
    self:remove_self()
    return s:ret(-1)
end
