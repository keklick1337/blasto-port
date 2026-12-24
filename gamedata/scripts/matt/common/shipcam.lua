-- Script shipCam (OBJ) of the item COMMON in MATT.
-- The camera of the landing in SPORT1. Loads the item with the scene and goes on with the script ShipCam in it, which
-- differs from this one only by its large S. theShip starts it.
script("shipCam", "OBJ", function(self, s)
    s:load_module_item("", "ShipCam", 1)
    self:spawn("ShipCam")
end)
