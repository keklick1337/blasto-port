-- Script EDOORSW (OBJ) of the item COMMON in MATT.
-- The door of the escape pod that brings Blasto to the desert (model MATRULE). In the scene of the arrival (EPodCam) it
-- flies off and stays on the ground; that is done by EDoorSw in the item EpodCam. The shared value "EDOORSW" is 1 when
-- it has happened.
-- script_short_a: that value at the start. vector_a: where the door lands, set by the scripts of the scene.
script("EDOORSW", "OBJ", function(self, s)
    local found
    self.draw_depth_offset = -100
    self.no_object_collision = 1
    self:on_event(part.lie_on_ground, event.script_31)
    found, self.script_short_a = self:get_shared_value("EDOORSW", 0)
    if found ~= 0 then
        if self.script_short_a ~= 0 then
            -- It lies there already: hidden until EPODCAM has said where.
            self.hidden = 1
            return
        end
    end
    s:load_module_item("", "EpodCam", 1)
    -- event.deflected is only a signal here: fly off.
    self:on_event("EDoorSw", event.deflected)
end)

-- Event 31: the scene was skipped or is long over. Puts the door to its last place at once.
function part.lie_on_ground(self, s)
    local found
    self:stop_script("flyoff")
    self.hidden = 0
    self.rot_x = 2100
    self.rot_y = -600
    self.rot_z = -300
    self.pos_x = self.vector_a_x
    self.pos_y = self.vector_a_y
    self.pos_z = self.vector_a_z
    self.vel_x = 0
    self.vel_y = 0
    self.vel_z = 0
    self.forward_speed = 0
    -- The value itself goes to script_short_c and is not used.
    found, self.script_short_c = self:get_shared_value("EDOORSW", 0)
    if found ~= 0 then
        self:set_shared_value("EDOORSW", 0, 1)
    else
        self:create_shared_value("EDOORSW", 0, 1)
    end
end
