"""What is written on the small plates in the cockpit, and where on their picture. Read by paint_cockpit.py, which writes them, and by cockpit.py, which puts them up."""
ACROSS, DOWN = 8, 16            # plates on the picture
PLATES = ["CANOPY", "JETTISON", "MASTER ARM", "FUEL PUMP", "COOLANT", "LIFE SUPPORT", "O2 MIX", "CABIN PRESS",
          "BUS A", "BUS B", "REACTOR", "SHIELD GEN", "CAPACITOR", "RADAR", "COMMS", "TRANSPONDER",
          "NAV LIGHTS", "FLOOD", "PANEL LT", "DEFROST", "GYRO", "RCS", "MAG BOOTS", "SEAT ARM",
          "HATCH", "GUN SLED", "LASER L", "LASER R", "FLARES", "RACK 1", "RACK 2", "CARGO LOCK",
          "FIRE L", "FIRE R", "EXT. PWR", "BLEED AIR", "HYD 1", "HYD 2", "TRIM", "YAW DAMP",
          "TEST", "RESET", "AUTO", "MANUAL", "ON / OFF", "EMERGENCY", "PULL", "PUSH",
          "ENGINE L", "ENGINE R", "IGNITION", "HOLD", "CRUISE", "FULL DRIVE", "THROTTLE", "BOOST",
          "NO STEP", "NO HANDHOLD", "RESCUE", "28 V DC", "SERIAL 0417", "KESTREL YARD", "INSPECTED", "CHECK SEALS"]
SCALES = ["dial", "ticks", "stripes", "arrows"]         # in the rows below: drawings
WARNINGS = ["MASTER CAUTION", "HULL", "SHIELD", "HEAT", "FUEL LOW", "MISSILE", "O2 LOW", "MASS LOCK"]      # on lamps


def cell(name):
    """Column and row."""
    if name in PLATES:
        i = PLATES.index(name)
    elif name in WARNINGS:
        i = 9 * ACROSS + WARNINGS.index(name)
    else:
        i = 10 * ACROSS + SCALES.index(name)
    return i % ACROSS, i // ACROSS


def corners(name, inset=0.004):
    """u0, v0, u1, v1 on the picture, v from its top."""
    x, y = cell(name)
    return (x / ACROSS + inset, y / DOWN + inset, (x + 1) / ACROSS - inset, (y + 1) / DOWN - inset)
