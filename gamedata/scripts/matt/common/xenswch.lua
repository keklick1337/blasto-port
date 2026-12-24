-- Script XENSWCH (TAGGED) of the item COMMON in MATT.
-- A switch like BUTTON (FORT1) that the small alien of the xenomatic can press too: it tells its place by the shared
-- values SWPOSX, SWPOSY and SWPOSZ with its id, and Xwalker goes there and sets the shared value "SWITCH".
-- vector_a: the middle of the switch. script_int_a: 1 = pressed.
script("XENSWCH", "TAGGED", function(self, s)
    local found
    -- The part of the level may not be there yet.
    while true do
        found, self.vector_a_x, self.vector_a_y, self.vector_a_z = self:get_part_center(0)
        if found ~= 0 then
            break
        end
        s:wait(5)
    end
    -- Writes its place down, or makes the three values the first time.
    found, self.script_int_a = self:get_surface_shared_value("SWPOSX", self.id)
    if found ~= 0 then
        self:set_surface_shared_value("SWPOSX", self.id, self.vector_a_x)
        self:set_surface_shared_value("SWPOSY", self.id, self.vector_a_y)
        self:set_surface_shared_value("SWPOSZ", self.id, self.vector_a_z)
    else
        self:create_surface_shared_value("SWPOSX", self.id, self.vector_a_x)
        self:create_surface_shared_value("SWPOSY", self.id, self.vector_a_y)
        self:create_surface_shared_value("SWPOSZ", self.id, self.vector_a_z)
    end
    self.script_int_a = 0
    -- The red light and the player's use button work as with BUTTON.
    self:spawn(at("BUTTON", "make_red_light"))
    s:call(part.check_pressed)
end)

-- Subroutine, and started again by each change of a shared value: when it is pressed it sounds and stays so for good.
-- The result is 1 as long as it is not pressed; nobody uses it.
function part.check_pressed(self, s)
    local found, not_pressed
    found, self.script_int_a = self:get_surface_shared_value("SWITCH", self.id)
    not_pressed = b2i(found == 0)
    if not_pressed ~= 0 then
        self:on_event(part.check_pressed, event.shared_value_changed)
        return s:ret(not_pressed)
    end
    not_pressed = b2i(self.script_int_a == 0)
    if not_pressed ~= 0 then
        self:on_event(part.check_pressed, event.shared_value_changed)
        return s:ret(not_pressed)
    end
    game.play_sound_at("amfx", 1, self.vector_a_x, self.vector_a_y, self.vector_a_z)
    -- From now on messages are only taken and thrown away, and BUTTON shows it as pressed.
    self:remove_trigger(event.message_received)
    self:on_event(at("TFIREBL", "on_message_received"), event.message_received, 1)
    self:spawn(at("BUTTON", "show_state"))
    return s:ret(not_pressed)
end
