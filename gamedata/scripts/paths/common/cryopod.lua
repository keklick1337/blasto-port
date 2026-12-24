-- Script CRYOPOD (OBJ) of the item COMMON in PATHS.
-- A capsule from which enemies come (SPORT3). This is only the starter: it loads the real script CRYMAIN,
-- invisible until that is there.
script("CRYOPOD", "OBJ", function(self, s)
    self.hidden = 1
    if s:is_script_loaded("CRYMAIN") == 0 then
        s:load_module_item("PATHS", "CRYMAIN", 1)
    end
    self.hidden = 0
    self:spawn("CRYMAIN")
end)
