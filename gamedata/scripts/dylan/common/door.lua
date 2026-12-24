-- Script DOOR (OBJ) of the item COMMON in DYLAN.
-- A door that swings open when someone runs into it, and stays open for good. SPORT2 has two.
script("DOOR", "OBJ", function(self, s)
    -- s[-1]: 1 when the door has been opened before
    s:reserve(1)
    local door_number = self:get_model_number()
    s:push(door_number)
    -- With the pushed number on top the script's own value is s[-2] for a moment.
    local flag_exists
    flag_exists, s[-2] = self:get_shared_value("DOORFLG", s[-1])
    s:pop(1)
    if flag_exists == 0 then
        door_number = self:get_model_number()
        s[-1] = 0
        self:create_shared_value("DOORFLG", door_number, 0)
    end
    if s[-1] ~= 0 then
        s:call(part.open_door)
    end
    self:set_drag(0, 0, 0)
    self:on_event(part.on_touched_wall, event.touched_wall)
end)

-- Someone ran into the door, s[-1] says who.
function part.on_touched_wall(self, s)
    s:reserve(1)
    -- script_int_a, from the placement: the kinds of actors that may open it (bits of collision_kind: 1 player,
    -- 2 enemy ...), 0 = everybody. Both doors of SPORT2 have 2: only enemies open them.
    if self.script_int_a ~= 0 then
        self.object_a = s[-1]
        if self.object_a.collision_kind & self.script_int_a == 0 then
            self:on_event(part.on_touched_wall, event.touched_wall)
            return
        end
    end
    s:call(part.open_door)
    s:wait(100)
    self:on_event(part.on_touched_wall, event.touched_wall)
end

-- Notes that the door is open and turns it by a quarter turn (1024) in 16 ticks. Nothing to do when it is open.
function part.open_door(self, s)
    local still_opening
    self:set_shared_value("DOORFLG", self:get_model_number(), 1)
    while true do
        still_opening = b2i(self.rot_y < 1024)
        if still_opening == 0 then
            break
        end
        self.rot_y = self.rot_y + 64
        s:wait(1)
    end
    return s:ret(still_opening)
end
