-- Script KFC (OBJ) of the item COMMON in PATHS.
-- The big bird in DESERT1 that Blasto can ride. This is only the starter: it loads the real script KFCMAIN.
script("KFC", "OBJ", function(self, s)
    s:load_module_item("PATHS", "KFCMAIN", 1)
    self:spawn("KFCMAIN")
end)
