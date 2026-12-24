-- Script SAFPATH (TAGGED) of the item FORT5 in MATT.
-- The piece of floor that is left at the end of the last fight. When the robot's head has crashed (ROBOTH makes the
-- shared value SAFPATH) and Blasto stands still on it, it sets the value to 1, and the last scene begins.
script("SAFPATH", "TAGGED", function(self, s)
    self:on_event(part.on_message_received, event.message_received)
    self:on_event(part.on_shared_value_changed, event.shared_value_changed)
end)

-- Once the value is 1 (set here or by another polygon group of this name) the messages are only taken and thrown away,
-- by a part of the script TFIREBL. script_int_a: the value.
function part.on_shared_value_changed(self, s)
    local found
    found, self.script_int_a = self:get_surface_shared_value("SAFPATH", 0)
    if found ~= 0 then
        if self.script_int_a ~= 0 then
            self:remove_trigger(event.message_received)
            self:on_event(at("TFIREBL", "on_message_received"), event.message_received, 1)
            return
        end
    end
    self:on_event(part.on_shared_value_changed, event.shared_value_changed)
end

-- Something touched the floor. script_int_a: kind of the message, script_int_b: which part of the floor, not used.
function part.on_message_received(self, s)
    s:reserve(1)
    while true do
        local received
        received, self.script_int_a, self.script_int_b = s:receive_message()
        if received == 0 then
            self:on_event(part.on_message_received, event.message_received)
            return
        end
        -- s[-1]: the shared value; as long as it does not exist the head still flies.
        local head_crashed
        head_crashed, s[-1] = self:get_surface_shared_value("SAFPATH", 0)
        if head_crashed ~= 0 then
            self.object_a = game.player
            -- Kind 4: stood on. The name of the command misleads: it tells whether the player stands idle.
            local stood_on = self.script_int_a == 4
            local player_idle = game.is_player_firing()
            if stood_on and player_idle ~= 0 then
                break
            end
        end
    end
    self:set_surface_shared_value("SAFPATH", 0, 1)
    self:on_event(at("TFIREBL", "on_message_received"), event.message_received, 1)
end
