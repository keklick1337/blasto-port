-- Script DISCOD (OBJ) of the item COMMON in BUZZ.
-- One of the two invisible fields at the door of the dance club in CITY1. Whoever walks through the inner one switches
-- the dance music on, through the outer one off. The group script dmcom does the switching.
-- From the placement: script_int_a = how many times wider the field is, script_int_b = 1 music on, 0 off.

-- Makes the marker an invisible field that notices the player, and puts it into the group of both fields.
script("DISCOD", "OBJ", function(self, s)
    self.collision_kind = 32 -- a pickup: touching it raises event.used
    self.collision_mask = 0
    self.no_object_collision = 1
    self.drag_x = 0
    self.drag_y = 0
    self.drag_z = 0
    self.gravity = 0
    if self.script_int_a ~= 0 then
        self.width = self.width * self.script_int_a
        self.depth = self.depth * self.script_int_a
        local wide_scale = i32(4096 * self.script_int_a) -- 4096 = 1.0; the height stays
        self.scale_x = wide_scale
        self.scale_z = wide_scale
        self.scale_y = 4096
    end
    if game.unknown_128 == 0 then -- never set; most likely a switch of the makers to show the markers
        self.hidden = 1
    end
    self:on_event(part.on_used, event.used)
    self:join_group("DISCOM", 0, "dmcom")
end)

-- The player is in the field: tells the group whether the music shall play, at most every 5 ticks.
function part.on_used(self, s)
    local _
    local music_on = self.script_int_b
    local club = s:with(self.group)
    club:raise_event(3, music_on) -- 3 = event.level_left, on a group free for other uses
    _ = s:end_with()
    s:wait(5)
    self:on_event(part.on_used, event.used)
end
