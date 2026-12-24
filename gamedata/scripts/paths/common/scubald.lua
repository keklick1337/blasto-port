-- Script scubald (COMMON) of the item COMMON in PATHS.
-- Belongs to the group of the divers on the shore (SCUBALD), not to one of them: loads the model of the swimming
-- diver, SCUBA, once for all and tells the members when it is there.
script("scubald", "COMMON", function(self, s)
    self:on_event(part.on_model_loaded, event.model_loaded)
    self:request_model("SCUBA", 0)
end)

-- SCUBA is there: object_a = 1 tells it to divers that come later, those that wait get the event.
function part.on_model_loaded(self, s)
    local _
    self.object_a = 1
    -- object_c: the member of the group whose turn it is.
    self.object_c = self.first_member
    while self.object_c ~= 0 do
        local member = s:with(self.object_c)
        -- 1 is event.model_loaded.
        member:raise_event(1)
        _ = s:end_with()
        self.object_c = self.object_c.next_in_group
    end
end
