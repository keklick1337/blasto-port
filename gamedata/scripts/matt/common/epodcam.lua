-- Script EPODCAM (OBJ) of the item COMMON in MATT.
-- Stands in the desert at the place where the escape pod lands. At the first visit it starts the scene of the arrival
-- (EPodCam); later it only puts the door of the pod to where it fell.
-- script_short_a: 1 = the scene was there. object_b: the door.
script("EPODCAM", "OBJ", function(self, s)
    local found, _
    found, self.script_short_a = self:get_shared_value("EDOORSW", 0)
    if found ~= 0 then
        if self.script_short_a ~= 0 then
            -- MATRULE is the model of the door; it may not be loaded yet.
            while true do
                local door = game.find_actor_by_model("MATRULE")
                self.object_b = door
                if door ~= 0 then
                    break
                end
                s:wait(10)
            end
            _, self.object_b.vector_a_x, self.object_b.vector_a_y, self.object_b.vector_a_z = self:get_mark_of_model(5)
            self.object_b.vector_a_y = self.object_b.vector_a_y - 300
            -- 31: lie on the ground (EDOORSW).
            local fallen_door = s:with(self.object_b)
            fallen_door:raise_event(31)
            _ = s:end_with()
            return
        end
    end
    s:load_module_item("MATT", "EpodCam", 1)
    self:spawn("EPodCam")
end)
