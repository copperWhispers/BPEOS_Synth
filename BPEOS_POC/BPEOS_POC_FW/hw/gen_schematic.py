#!/usr/bin/env python3
"""Generate bpeos_wiring.kicad_sch (KiCad 7 format) - breadboard wiring for the BPEOS synth."""
import uuid, math

def U(): return str(uuid.uuid4())
ROOT = U()
PROJECT = "bpeos_wiring"
G = 2.54
F = '(effects (font (size 1.27 1.27)))'
FH = '(effects (font (size 1.27 1.27)) hide)'

DS = {
 "nucleo": "https://www.st.com/resource/en/user_manual/um1724-stm32-nucleo64-boards-mb1136-stmicroelectronics.pdf",
 "mcu":    "https://www.st.com/resource/en/datasheet/stm32f446re.pdf",
 "rm":     "https://www.st.com/resource/en/reference_manual/rm0390-stm32f446xx-advanced-armbased-32bit-mcus-stmicroelectronics.pdf",
 "pcm":    "https://www.ti.com/lit/ds/symlink/pcm5102a.pdf",
 "oled":   "https://cdn-shop.adafruit.com/datasheets/SSD1306.pdf",
 "opto":   "https://www.lcsc.com/product-detail/C898994.html",
 "flash":  "https://www.winbond.com/resource-files/w25q128jv%20revf%2003272018%20plus.pdf",
 "diode":  "https://assets.nexperia.com/documents/data-sheet/1N4148_1N4448.pdf",
 "midi":   "https://midi.org/5-pin-din-electrical-specs",
}

libsyms = {}     # lib_id -> sexpr
BODY_HW = {}
pin_tbl = {}     # lib_id -> {number: (px, py, angle)}
items = []       # sheet items
pwr_n = [0]
POWER_VAL = [None]

def prop(name, val, x, y, hide=False, ang=0, justify=None):
    j = f' (justify {justify})' if justify else ''
    eff = f'(effects (font (size 1.27 1.27)){j}{" hide" if hide else ""})'
    return f'(property "{name}" "{val}" (at {x:.2f} {y:.2f} {ang}) {eff})'

def pin_sx(typ, num, name, x, y, ang, length=G, hide_name=False):
    return (f'(pin {typ} line (at {x:.2f} {y:.2f} {ang}) (length {length})'
            f' (name "{name}" {F}) (number "{num}" {F}))')

# ---------- library symbols ----------
def box_symbol(lib_id, ref, left, right, width, ds="", body_extra="", pl=5.08, hide_num=False):
    """left/right: lists of (number, name, type); None = spacer row."""
    n = max(len(left), len(right))
    top = G * math.ceil((n + 1) / 2)
    bot = top - G * (n + 1)
    hw = width / 2
    pins, tbl = [], {}
    for i, p in enumerate(left):
        if p is None: continue
        y = top - G * (i + 1); x = -hw - pl
        pins.append(pin_sx(p[2], p[0], p[1], x, y, 0, pl)); tbl[p[0]] = (x, y, 0)
    for i, p in enumerate(right):
        if p is None: continue
        y = top - G * (i + 1); x = hw + pl
        pins.append(pin_sx(p[2], p[0], p[1], x, y, 180, pl)); tbl[p[0]] = (x, y, 180)
    name = lib_id.split(":")[1]
    s = (f'(symbol "{lib_id}"{" (pin_numbers hide)" if hide_num else ""} (pin_names (offset 1.016)) (in_bom yes) (on_board yes)\n'
         f'  {prop("Reference", ref, -hw, top + 1.27, justify="left bottom")}\n'
         f'  {prop("Value", name, -hw, bot - 1.27, justify="left top")}\n'
         f'  {prop("Footprint", "", 0, 0, True)}\n  {prop("Datasheet", ds, 0, 0, True)}\n'
         f'  (symbol "{name}_0_1" (rectangle (start {-hw:.2f} {top:.2f}) (end {hw:.2f} {bot:.2f})'
         f' (stroke (width 0.254) (type default)) (fill (type background))) {body_extra})\n'
         f'  (symbol "{name}_1_1" {" ".join(pins)}))')
    libsyms[lib_id] = s; pin_tbl[lib_id] = tbl; BODY_HW[lib_id] = hw

def two_pin(lib_id, ref, graphic, t1="passive", t2="passive", n1="~", n2="~", ds=""):
    name = lib_id.split(":")[1]
    tbl = {"1": (0, 3.81, 270), "2": (0, -3.81, 90)}
    s = (f'(symbol "{lib_id}" (pin_numbers hide) (pin_names (offset 0) hide) (in_bom yes) (on_board yes)\n'
         f'  {prop("Reference", ref, 2.54, 1.27, justify="left")}\n  {prop("Value", name, 2.54, -1.27, justify="left")}\n'
         f'  {prop("Footprint", "", 0, 0, True)}\n  {prop("Datasheet", ds, 0, 0, True)}\n'
         f'  (symbol "{name}_0_1" {graphic})\n'
         f'  (symbol "{name}_1_1" {pin_sx(t1, "1", n1, 0, 3.81, 270, 1.27)} {pin_sx(t2, "2", n2, 0, -3.81, 90, 1.27)}))')
    libsyms[lib_id] = s; pin_tbl[lib_id] = tbl

ST = '(stroke (width 0.254) (type default)) (fill (type none))'
two_pin("bpeos:R", "R", f'(rectangle (start -1.016 2.54) (end 1.016 -2.54) {ST})')
two_pin("bpeos:C", "C", f'(polyline (pts (xy -2.032 0.762) (xy 2.032 0.762)) (stroke (width 0.508) (type default)) (fill (type none)))'
                        f' (polyline (pts (xy -2.032 -0.762) (xy 2.032 -0.762)) (stroke (width 0.508) (type default)) (fill (type none)))'
                        f' (polyline (pts (xy 0 2.54) (xy 0 0.762)) {ST}) (polyline (pts (xy 0 -2.54) (xy 0 -0.762)) {ST})')
# diode drawn cathode-up: pin1 = K (top), pin2 = A (bottom)
two_pin("bpeos:D", "D", f'(polyline (pts (xy -1.27 1.27) (xy 1.27 1.27)) {ST}) (polyline (pts (xy -1.27 -1.27) (xy 1.27 -1.27) (xy 0 1.27) (xy -1.27 -1.27)) {ST})'
                        f' (polyline (pts (xy 0 2.54) (xy 0 -2.54)) {ST})', n1="K", n2="A", ds=DS["diode"])
two_pin("bpeos:SW_Push", "SW", f'(circle (center 0 1.524) (radius 0.508) {ST}) (circle (center 0 -1.524) (radius 0.508) {ST})'
                              f' (polyline (pts (xy 1.27 2.032) (xy 1.27 -2.032)) {ST}) (polyline (pts (xy 1.27 0) (xy 2.54 0)) {ST})')
box_symbol("bpeos:NUCLEO-F446RE", "U", left=[
    ("CN7-18", "+5V", "power_out"), None, ("CN7-16", "+3V3", "power_out"), None, ("CN7-20", "GND", "power_out"), None,
    ("CN10-33", "PA10/USART1_RX(D2)", "bidirectional"), None,
    ("CN7-28", "PA0/ADC1_IN0(A0)", "bidirectional"), ("CN7-38", "PC0/BTN_UP(A5)", "bidirectional"),
    ("CN7-35", "PC2/BTN_DOWN", "bidirectional"), None,
    ("CN10-23", "PA8/TRACE(D7)", "bidirectional")],
  right=[("CN10-16", "PB12/I2S2_WS", "bidirectional"), ("CN10-30", "PB13/I2S2_CK", "bidirectional"),
    ("CN10-26", "PB15/I2S2_SD", "bidirectional"), None,
    ("CN10-3", "PB8/I2C1_SCL(D15)", "bidirectional"), ("CN10-5", "PB9/I2C1_SDA(D14)", "bidirectional"), None,
    ("CN10-22", "PB2/QSPI_CLK", "bidirectional"), ("CN10-17", "PB6/QSPI_NCS(D10)", "bidirectional"),
    ("CN10-1", "PC9/QSPI_IO0", "bidirectional"), ("CN7-1", "PC10/QSPI_IO1", "bidirectional")],
  width=45.72, ds=DS["nucleo"], pl=7.62)
box_symbol("bpeos:PCM5102A_module", "U",
  left=[("VIN", "VIN", "power_in"), ("GND", "GND", "power_in"), ("3V", "3V(OUT)", "power_out"), None,
        ("WSEL", "WSEL=LRCK", "input"), ("BCK", "BCK", "input"), ("DIN", "DIN", "input"), ("MCK", "MCK=SCK", "input")],
  right=[("DE", "DE", "input"), ("FIL", "FIL", "input"), ("MU", "MU=XSMT", "input"), ("FM", "FM", "input"), None,
         ("LOUT", "LOUT", "output"), ("ROUT", "ROUT", "output"), ("G", "G=AUDIO_GND", "passive")], width=33.02, ds=DS["pcm"], hide_num=True)
box_symbol("bpeos:SSD1306_I2C_module", "U",
  left=[("GND", "GND", "power_in"), ("VCC", "VCC", "power_in"), None, ("SCL", "SCL", "input"), ("SDA", "SDA", "bidirectional")],
  right=[], width=12.7, ds=DS["oled"], hide_num=True)
box_symbol("bpeos:6N138", "U",
  left=[("1", "NC", "no_connect"), ("2", "ANODE", "passive"), ("3", "CATHODE", "passive"), ("4", "NC", "no_connect")],
  right=[("8", "VCC", "power_in"), None, ("7", "VB", "passive"), ("6", "VO", "open_collector"), None, ("5", "GND", "power_in")],
  width=15.24, ds=DS["opto"])
box_symbol("bpeos:W25Q128JV_SOIC8", "U",
  left=[("1", "/CS", "input"), ("2", "DO(IO1)", "bidirectional"), ("3", "/WP(IO2)", "input"), ("4", "GND", "power_in")],
  right=[("8", "VCC", "power_in"), None, ("7", "/HOLD(IO3)", "input"), None, ("6", "CLK", "input"), ("5", "DI(IO0)", "bidirectional")],
  width=27.94, ds=DS["flash"])
box_symbol("bpeos:MIDI_IN_DIN5", "J",
  left=[], right=[("4", "SOURCE(+)", "passive"), ("5", "SINK(-)", "passive"), ("2", "SHIELD", "passive"),
                  ("1", "NC", "passive"), ("3", "NC", "passive")], width=15.24, ds=DS["midi"])
box_symbol("bpeos:POT_10k", "RV", left=[], right=[("1", "END", "passive"), None, ("2", "WIPER", "passive"), None, ("3", "END", "passive")],
           width=10.16)
box_symbol("bpeos:TestPoint", "TP", left=[("1", "TP", "passive")], right=[], width=7.62, hide_num=True)

def power_sym(name, up):
    lib = f"bpeos:{name}"
    if up:   g = f'(polyline (pts (xy 0 0) (xy 0 1.27)) {ST}) (polyline (pts (xy -0.762 1.27) (xy 0 2.54) (xy 0.762 1.27)) {ST})'
    else:    g = f'(polyline (pts (xy 0 0) (xy 0 -1.27) (xy 1.27 -1.27) (xy 0 -2.54) (xy -1.27 -1.27) (xy 0 -1.27)) {ST})'
    vy = 3.81 if up else -3.81
    libsyms[lib] = (f'(symbol "{lib}" (power) (pin_names (offset 0)) (in_bom yes) (on_board yes)\n'
        f'  {prop("Reference", "#PWR", 0, -5.08 if up else -6.35, True)}\n  {prop("Value", name, 0, vy)}\n'
        f'  {prop("Footprint", "", 0, 0, True)}\n  {prop("Datasheet", "", 0, 0, True)}\n'
        f'  (symbol "{name}_0_1" {g})\n'
        f'  (symbol "{name}_1_1" (pin power_in line (at 0 0 {90 if up else 270}) (length 0) hide (name "{name}" {F}) (number "1" {F}))))')
    pin_tbl[lib] = {"1": (0, 0, 0)}
power_sym("+5V", True); power_sym("+3V3", True); power_sym("GND", False)

# ---------- placement ----------
def inst(lib_id, ref, value, x, y, ds="", ang=0, show_ref=True, pins=None):
    pins = pins if pins is not None else list(pin_tbl[lib_id].keys())
    pr = [prop("Reference", ref, x, y - 2.54, hide=not show_ref), prop("Value", value, x, y + 2.54, hide=ref.startswith("#")),
          prop("Footprint", "", x, y, True), prop("Datasheet", ds, x, y, True)]
    if lib_id in ("bpeos:R", "bpeos:C", "bpeos:D", "bpeos:SW_Push"):
        pr[0] = prop("Reference", ref, x + 2.54, y - 1.27, justify="left"); pr[1] = prop("Value", value, x + 2.54, y + 1.27, justify="left")
    elif ref.startswith("#") and POWER_VAL[0]:
        pr[1] = POWER_VAL[0]
    elif not ref.startswith("#"):
        # box symbols: reference above-left, value below-left (match lib)
        tbl = pin_tbl[lib_id]; ys = [p[1] for p in tbl.values()]; xs = [p[0] for p in tbl.values()]
        hw = BODY_HW.get(lib_id, 5)
        top = max(ys) + G if ys else 5; bot = min(ys) - G if ys else -5
        pr[0] = prop("Reference", ref, x - hw, y - top - 1.27, justify="left bottom")
        pr[1] = prop("Value", value, x - hw, y - bot + 1.27, justify="left top")
    pin_list = " ".join(f'(pin "{p}" (uuid {U()}))' for p in pins)
    items.append(f'(symbol (lib_id "{lib_id}") (at {x:.2f} {y:.2f} {ang}) (unit 1) (in_bom yes) (on_board yes) (dnp no)\n'
                 f'  (uuid {U()})\n  ' + "\n  ".join(pr) + f'\n  {pin_list}\n'
                 f'  (instances (project "{PROJECT}" (path "/{ROOT}" (reference "{ref}") (unit 1)))))')

def wire(x1, y1, x2, y2):
    items.append(f'(wire (pts (xy {x1:.2f} {y1:.2f}) (xy {x2:.2f} {y2:.2f})) (stroke (width 0) (type default)) (uuid {U()}))')

def label(net, x, y, d):
    ang, just = {"L": (180, "right"), "R": (0, "left"), "U": (0, "left"), "D": (0, "left")}[d]
    items.append(f'(label "{net}" (at {x:.2f} {y:.2f} {ang}) (fields_autoplaced) (effects (font (size 1.27 1.27)) (justify {just} bottom)) (uuid {U()}))')

def power(net, x, y, d):
    up = net != "GND"
    rot = ({"U": 0, "D": 180, "L": 90, "R": 270} if up else {"D": 0, "U": 180, "L": 270, "R": 90})[d]
    pwr_n[0] += 1
    vx, vy, j = {"L": (x - 4.5, y, "right"), "R": (x + 4.5, y, "left"), "U": (x, y - 4.0, None), "D": (x, y + 4.0, None)}[d]
    POWER_VAL[0] = prop("Value", net, vx, vy, justify=j)
    inst(f"bpeos:{net}", f"#PWR{pwr_n[0]:02d}", net, x, y, ang=rot, show_ref=False, pins=["1"])
    POWER_VAL[0] = None

def glabel(net, x, y, d):
    ang, just = {"L": (180, "right"), "R": (0, "left")}[d]
    items.append(f'(global_label "{net}" (shape passive) (at {x:.2f} {y:.2f} {ang}) (fields_autoplaced) (effects (font (size 1.27 1.27)) (justify {just}))'
                 f' (uuid {U()}) (property "Intersheetrefs" "${{INTERSHEET_REFS}}" (at {x:.2f} {y:.2f} 0) (effects (font (size 1.27 1.27)) hide)))')

def noconn(x, y): items.append(f'(no_connect (at {x:.2f} {y:.2f}) (uuid {U()}))')

def text(s, x, y, size=1.27, bold=False):
    s = s.replace('"', "'").replace("\n", "\\n")
    b = " bold" if bold else ""
    items.append(f'(text "{s}" (at {x:.2f} {y:.2f} 0) (effects (font (size {size} {size}){b}) (justify left top)) (uuid {U()}))')

def part(lib_id, ref, value, x, y, nets, ds="", stub=2 * G):
    """nets: {pin_number: net}; net 'NC' = no-connect, '+5V'/'+3V3'/'GND' = power symbol, else a label."""
    inst(lib_id, ref, value, x, y, ds=ds)
    for num, (px, py, pa) in pin_tbl[lib_id].items():
        tx, ty = x + px, y - py
        net = nets.get(num)
        if net is None: raise SystemExit(f"{ref} pin {num} has no net")
        if net == "NC": noconn(tx, ty); continue
        d = {0: "L", 180: "R", 270: "U", 90: "D"}[pa]
        dx, dy = {"L": (-stub, 0), "R": (stub, 0), "U": (0, -stub), "D": (0, stub)}[d]
        ex, ey = tx + dx, ty + dy
        wire(tx, ty, ex, ey)
        if net in ("+5V", "+3V3", "GND") and d in ("U", "D"): power(net, ex, ey, d)
        elif net in ("+5V", "+3V3", "GND"): glabel(net, ex, ey, d)
        else: label(net, ex, ey, d)

# ---- U1 NUCLEO ----
part("bpeos:NUCLEO-F446RE", "U1", "NUCLEO-F446RE", 106.68, 147.32, {
  "CN7-18": "+5V", "CN7-16": "+3V3", "CN7-20": "GND", "CN10-33": "MIDI_RX", "CN7-28": "POT_CUTOFF",
  "CN7-38": "BTN_UP", "CN7-35": "BTN_DOWN", "CN10-23": "TRACE_RENDER",
  "CN10-16": "I2S_LRCK", "CN10-30": "I2S_BCK", "CN10-26": "I2S_DIN", "CN10-3": "I2C_SCL", "CN10-5": "I2C_SDA",
  "CN10-22": "QSPI_CLK", "CN10-17": "QSPI_NCS", "CN10-1": "QSPI_IO0", "CN7-1": "QSPI_IO1"}, ds=DS["nucleo"])

# ---- Audio DAC ----
text("AUDIO: Adafruit PCM5102 I2S DAC (I2S2, 48 kHz)", 190.5, 33.02, 1.778, True)
part("bpeos:PCM5102A_module", "U2", "Adafruit PCM5102 I2S DAC", 215.9, 60.96, {
  "VIN": "+5V", "GND": "GND", "3V": "NC", "WSEL": "I2S_LRCK", "BCK": "I2S_BCK", "DIN": "I2S_DIN", "MCK": "GND",
  "DE": "NC", "FIL": "NC", "MU": "NC", "FM": "NC", "LOUT": "AMP_IN_L", "ROUT": "AMP_IN_R", "G": "AMP_IN_GND"}, ds=DS["pcm"])
text("WSEL = LRCK (word select). MCK = the chip's SCK: tie to GND so it uses its PLL; never leave it floating.\n"
     "3V is the board's own 3.3 V OUTPUT: leave unconnected. DE, FIL, MU, FM have safe defaults on the board\n"
     "(MU = XSMT: low mutes). LOUT/ROUT/G = line level to the amplifier input; not for headphones (>= 1k load).", 190.5, 82.55)

# ---- OLED ----
text("DISPLAY: SSD1306 128x64 I2C (0x3C)", 299.72, 33.02, 1.778, True)
part("bpeos:SSD1306_I2C_module", "U3", "SSD1306 OLED 0.96in", 327.66, 48.26, {
  "GND": "GND", "VCC": "+3V3", "SCL": "I2C_SCL", "SDA": "I2C_SDA"}, ds=DS["oled"])
text("Module pin ORDER varies (GND-VCC or VCC-GND): wire by the silkscreen.\n"
     "Most modules already carry 4.7k-10k I2C pull-ups. Driver works (100 kHz, per-row updates).", 299.72, 63.5)

# ---- QSPI flash ----
text("FLASH: W25Q128JV (SOIC-8 on DIP adapter), QUADSPI bank 1", 190.5, 101.6, 1.778, True)
part("bpeos:W25Q128JV_SOIC8", "U5", "W25Q128JVSIQ", 220.98, 121.92, {
  "1": "QSPI_NCS", "2": "QSPI_IO1", "3": "+3V3", "4": "GND", "8": "+3V3", "7": "+3V3", "6": "QSPI_CLK", "5": "QSPI_IO0"},
  ds=DS["flash"])
part("bpeos:R", "R4", "10k", 261.62, 121.92, {"1": "+3V3", "2": "QSPI_NCS"})
part("bpeos:C", "C2", "100n", 274.32, 121.92, {"1": "+3V3", "2": "GND"})
text("F446RE (64-pin) has no QUADSPI_BK1_IO2 pin, so quad mode is impossible here:\n"
     "run single/dual SPI on IO0/IO1, /WP and /HOLD tied high. R4 keeps /CS high during reset.\n"
     "C2 as close to pin 8 as the breadboard allows. Driver is a stub for now.", 190.5, 137.16)

# ---- Controls ----
text("CONTROLS", 299.72, 101.6, 1.778, True)
part("bpeos:POT_10k", "RV1", "10k lin", 304.8, 119.38, {"1": "+3V3", "2": "POT_CUTOFF", "3": "GND"})
part("bpeos:SW_Push", "SW1", "UP", 335.28, 119.38, {"1": "BTN_UP", "2": "GND"})
part("bpeos:SW_Push", "SW2", "DOWN", 353.06, 119.38, {"1": "BTN_DOWN", "2": "GND"})
part("bpeos:TestPoint", "TP1", "scope", 393.7, 119.38, {"1": "TRACE_RENDER"})
text("Pot ends on 3V3/GND only (never 5V: the ADC tops out at VDDA).\n"
     "Buttons to GND, internal pull-ups. Pot = cutoff, UP/DOWN = waveform.\n"
     "TP1: PA8 high while a 64-frame block renders (TST-04).", 299.72, 137.16)

# ---- MIDI IN ----
text("MIDI IN: DIN-5 -> 6N138 -> USART1 RX (31250 baud), per MIDI CA-033", 190.5, 167.64, 1.778, True)
part("bpeos:MIDI_IN_DIN5", "J1", "DIN-5 female (MIDI IN)", 193.04, 195.58,
     {"4": "MIDI_SRC", "5": "MIDI_K", "2": "NC", "1": "NC", "3": "NC"}, ds=DS["midi"])
part("bpeos:R", "R1", "220", 236.22, 187.96, {"1": "MIDI_SRC", "2": "MIDI_A"})
part("bpeos:D", "D1", "1N4148", 254.0, 195.58, {"1": "MIDI_A", "2": "MIDI_K"}, ds=DS["diode"])
part("bpeos:6N138", "U4", "6N138", 297.18, 195.58, {
  "1": "NC", "2": "MIDI_A", "3": "MIDI_K", "4": "NC", "8": "+5V", "7": "OPTO_VB", "6": "MIDI_RX", "5": "GND"}, ds=DS["opto"])
part("bpeos:R", "R2", "1k", 340.36, 187.96, {"1": "+3V3", "2": "MIDI_RX"})
part("bpeos:R", "R3", "4k7", 355.6, 195.58, {"1": "OPTO_VB", "2": "GND"})
part("bpeos:C", "C1", "100n", 370.84, 187.96, {"1": "+5V", "2": "GND"})
text("D1 protects the opto LED against reverse polarity. J1 pin 2 stays unconnected on a MIDI IN.\n"
     "6N138 runs from 5V (its spec is at 4.5V min); VO is open collector, pulled to 3V3 by R2,\n"
     "so PA10 sees 0/3.3V. R3 speeds up turn-off. C1 across pins 8-5.\n"
     "DIN pin numbers: check against your socket's pinout (solder-side view is mirrored).", 190.5, 213.36)

# ---- Notes / datasheets ----
text("BPEOS synth: breadboard wiring for NUCLEO-F446RE", 12.7, 22.86, 2.54, True)
text("Matches bpeos-synth firmware: bsp/nucleo_f446re/board.h. Same net names as the code.\n"
     "U1 pin numbers are the Nucleo connector pins (CN7/CN10 morpho headers, UM1724), not MCU pins.\n"
     "Power from the ST-LINK USB. One common GND rail for everything.\n"
     "Select any part and press D (Show Datasheet) to open its datasheet.", 12.7, 30.48)
text("Bring-up order:\n"
     " 1. Board alone: flash, LD2 blinks, console prints HSE + task stats.\n"
     " 2. Add U2: hear the A4 test tone (held until the first MIDI note); scope BCK 3.072 MHz, LRCK 48 kHz.\n"
     " 3. Add MIDI (J1, R1-R3, D1, U4, C1): notes play, uart_err 0.\n"
     " 4. OLED, pot, buttons work in v0.2; flash driver comes later.", 12.7, 205.74)
ds_lines = ["Datasheets / references:",
  "U1  NUCLEO-F446RE (UM1724)  " + DS["nucleo"],
  "    STM32F446RE (DS10693, AF table 11)  " + DS["mcu"],
  "    RM0390 reference manual  " + DS["rm"],
  "U2  PCM5102A  " + DS["pcm"],
  "U3  SSD1306  " + DS["oled"],
  "U4  6N138  " + DS["opto"],
  "U5  W25Q128JV  " + DS["flash"],
  "D1  1N4148  " + DS["diode"],
  "J1  MIDI 5-pin DIN electrical spec (CA-033)  " + DS["midi"]]
text("\n".join(ds_lines), 12.7, 238.76)

# ---------- write ----------
tb = ('(title_block (title "BPEOS synth - breadboard wiring") (date "2026-10-20") (rev "0.2") '
      '(company "Kylian Delaplassette - UWE BPOS UFCFJ4-15-3") '
      '(comment 1 "Pin map = bpeos-synth bsp/nucleo_f446re/board.h") (comment 2 "Not yet verified on hardware"))')
out = (f'(kicad_sch (version 20230121) (generator eeschema)\n  (uuid {ROOT})\n  (paper "A3")\n  {tb}\n'
       f'  (lib_symbols\n    ' + "\n    ".join(libsyms.values()) + '\n  )\n  ' + "\n  ".join(items) +
       f'\n  (sheet_instances (path "/" (page "1")))\n)\n')
open(__import__("os").path.join(__import__("os").path.dirname(__file__) or ".", "bpeos_wiring.kicad_sch"), "w").write(out)
print("ok", len(items), "items")
