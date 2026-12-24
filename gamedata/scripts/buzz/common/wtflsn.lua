-- Script WTFLSN (OBJ) of the item COMMON in BUZZ.
-- The sound of a waterfall, by its name: an invisible marker (TRIGOBJ) in DESERT1 whose loop sound fades in.
-- param_b, from the placement: how many times larger the marker is, 0 = as it is.

-- Makes the marker a thing without collision, sizes it and starts the sound silently.
script("WTFLSN", "OBJ", function(self, s)
    self.collision_mask = 0
    self.no_object_collision = 1
    self.drag_x = 0
    self.drag_y = 0
    self.drag_z = 0
    self.gravity = 0
    if self.param_b ~= 0 then
        self.width = self.width * self.param_b
        self.height = self.height * self.param_b
        self.bottom_offset = self.bottom_offset * self.param_b
        self.depth = self.depth * self.param_b
        local scale = i32(4096 * self.param_b) -- 4096 = 1.0
        self.scale_x = scale
        self.scale_y = scale
        self.scale_z = scale
    end
    self.pos_y = self.pos_y - idiv(self.height, 2) -- half its height up: y grows downwards
    if game.unknown_128 == 0 then -- never set; most likely a switch of the makers to show the markers
        self.hidden = 1
    end
    s:wait(15)
    -- Again and again until there is a voice for it. 2112: number of the loop at this actor.
    while self:get_loop_sound(2112) == 0 do
        self:start_loop_sound("am03", 32, 2112)
        if self:get_loop_sound(2112) ~= 0 then
            self:set_loop_sound_volume(2112, -100) -- 100 percent softer: silent
            self.script_int_a = 45
            self:spawn_sibling(part.fade_in)
            break
        end
        s:wait(15)
    end
end)

-- Brings the sound from silence to its usual volume in one and a half seconds, or ends when the sound was lost.
-- script_int_a: ticks that are left.
function part.fade_in(self, s)
    while self.script_int_a ~= 0 do
        s:wait(1)
        self.script_int_a = self.script_int_a - 1
        if self:get_loop_sound(2112) == 0 then
            self.script_int_a = 0
        else
            self:set_loop_sound_volume(2112, idiv(i32(-100 * self.script_int_a), 45))
        end
    end
end
