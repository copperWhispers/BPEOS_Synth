#!/usr/bin/env python3
"""Generate the BPEOS_02_PCB KiCad project: custom-PCB schematic for the BPEOS synth.

Hierarchical, KiCad 7 file format (opens in 7/8/9/10). Symbols are copied from the stock KiCad
libraries in /usr/share/kicad/symbols, so pin numbers match the stock footprints.
Net names match the firmware (bsp/.../board.h). Outputs next to this script:
  BPEOS_02_PCB.kicad_sch + one .kicad_sch per sheet, expected_nets.json, bom.csv, NETLIST.md
"""
import uuid, math, os, json, csv, collections, copy
import sx
from sx import Q

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = HERE
PROJECT = "BPEOS_02_PCB"
G = 2.54
U = lambda: str(uuid.uuid4())
ROOT = U()
POWER = {"GND", "+5V", "+3V3", "+3.3VA", "VBUS", "VDDA"}       # nets drawn with power symbols
EFF = "(effects (font (size 1.27 1.27)){})"

FP = {
 "R": "Resistor_SMD:R_0603_1608Metric", "C": "Capacitor_SMD:C_0603_1608Metric", "C0805": "Capacitor_SMD:C_0805_2012Metric",
 "FB": "Inductor_SMD:L_0603_1608Metric", "F": "Fuse:Fuse_1206_3216Metric", "LED": "LED_SMD:LED_0603_1608Metric",
 "D": "Diode_SMD:D_SOD-123", "TP": "TestPoint:TestPoint_Pad_D1.5mm",
}

sheets = []
refs = collections.Counter()
parts = []                                   # (ref, value, footprint, mpn, dnp, sheet, note)
expected = collections.defaultdict(set)      # net -> {(ref, pin)}
custom_syms = {}
pinnames = {}                                # (ref, pin) -> pin name
net_sheet = {}                               # net -> first sheet title

def rot_vec(vx, vy, a):
    c, s = round(math.cos(math.radians(a))), round(math.sin(math.radians(a)))
    return vx * c + vy * s, -vx * s + vy * c

class Sheet:
    def __init__(s, fname, title, page, paper="A3"):
        s.fname, s.title, s.page, s.paper = fname, title, page, paper
        s.uuid = ROOT if page == 1 else U()
        s.symuuid = U()                      # uuid of the sheet symbol on the root
        s.path = f"/{ROOT}" if page == 1 else f"/{ROOT}/{s.symuuid}"
        s.items, s.libs, s.labels, s.nets = [], {}, [], set()
        s.pw = 0
        sheets.append(s)

    # ---- low level ----
    def wire(s, x1, y1, x2, y2):
        s.items.append(f'(wire (pts (xy {x1:.2f} {y1:.2f}) (xy {x2:.2f} {y2:.2f})) (stroke (width 0) (type default)) (uuid {U()}))')
    def junction(s, x, y):
        s.items.append(f'(junction (at {x:.2f} {y:.2f}) (diameter 0) (color 0 0 0 0) (uuid {U()}))')
    def noconn(s, x, y): s.items.append(f'(no_connect (at {x:.2f} {y:.2f}) (uuid {U()}))')
    def text(s, t, x, y, size=1.27, bold=False):
        t = t.replace('"', "'").replace("\n", "\\n")
        s.items.append(f'(text "{t}" (at {x * G:.2f} {y * G:.2f} 0) (effects (font (size {size} {size}){" bold" if bold else ""}) (justify left top)) (uuid {U()}))')
    def head(s, t, x, y): s.text(t, x, y, 2.0, True)
    def box(s, x1, y1, x2, y2):
        s.items.append(f'(rectangle (start {x1 * G:.2f} {y1 * G:.2f}) (end {x2 * G:.2f} {y2 * G:.2f}) (stroke (width 0.15) (type dash)) (fill (type none)) (uuid {U()}))')
    def label(s, net, x, y, d, force_global=False, vertical=False):
        s.labels.append((net, x, y, d, force_global, vertical)); s.nets.add(net)

    def lib(s, libname, sym):
        lid = f"{libname}:{sym}"
        if lid not in s.libs:
            s.libs[lid] = custom_syms[lid] if lid in custom_syms else sx.flat_symbol(libname, sym)
        return lid, s.libs[lid]

    def _inst(s, lid, symx, ref, value, x, y, rot, fp="", extra=(), dnp=False, fields=None, hide_val=False):
        props = []
        for p in sx.find(symx, "property"):
            name = str(p[1])
            if name not in ("Reference", "Value", "Footprint", "Datasheet"): continue
            at = sx.find(p, "at")[0]; px, py, pa = float(at[1]), float(at[2]), int(float(at[3]))
            eff = sx.dump(sx.find(p, "effects")[0])
            val = {"Reference": ref, "Value": value, "Footprint": fp or str(p[2]), "Datasheet": str(p[2])}[name]
            fx, fy = x + px, y - py
            if rot == 180: fx, fy = x - px, y + py
            if fields and name in fields:
                fx, fy, pa, just = fields[name]
                eff = EFF.format(f" (justify {just})" if just else "")
            if name == "Value" and hide_val: eff = EFF.format(" hide")
            props.append(f'(property "{name}" "{val}" (at {fx:.2f} {fy:.2f} {pa}) {eff})')
        for k, v in extra:
            props.append(f'(property "{k}" "{v}" (at {x:.2f} {y:.2f} 0) {EFF.format(" hide")})')
        nums = list(sx.pins(symx).keys())
        pinl = " ".join(f'(pin "{n}" (uuid {U()}))' for n in nums)
        s.items.append(f'(symbol (lib_id "{lid}") (at {x:.2f} {y:.2f} {rot}) (unit 1) (in_bom yes) (on_board yes) (dnp {"yes" if dnp else "no"})\n'
                       f'  (uuid {U()})\n  ' + "\n  ".join(props) + f'\n  {pinl}\n'
                       f'  (instances (project "{PROJECT}" (path "{s.path}" (reference "{ref}") (unit 1)))))')

    def power(s, net, x, y, d):
        """Power symbol with its pin at (x, y); d = direction the stub was travelling."""
        lid, symx = s.lib("power", net)
        up = net != "GND"
        rot = (180 if d == "D" else 0) if up else (180 if d == "U" else 0)
        s.pw += 1
        s._inst(lid, symx, f"#PWR{s.page}{s.pw:03d}", net, x, y, rot)
        s.nets.add(net)

    def flag(s, net, x, y):
        """PWR_FLAG on a net (tells ERC the net is driven)."""
        x, y = x * G, y * G
        lid, symx = s.lib("power", "PWR_FLAG"); s.pw += 1
        s._inst(lid, symx, f"#FLG{s.page}{s.pw:03d}", "PWR_FLAG", x + 4 * G, y, 0)
        s.wire(x, y, x + 4 * G, y)
        if net in POWER: s.power(net, x, y, "U" if net != "GND" else "D")
        else: s.label(net, x, y, "L")

    # ---- parts ----
    def part(s, libsym, prefix, value, x, y, nets, rot=0, fp="", mpn="", dnp=False, note="", fields=None, hide_val=False, stub=2):
        """x, y in grid units. nets: {pin: net | (net, opts)}; opts: stub (grid units), glabel (bool).
        net 'NC' = no-connect flag. Power nets get a power symbol on vertical stubs, a global label on horizontal ones."""
        libname, sym = libsym.split(":")
        lid, symx = s.lib(libname, sym)
        refs[prefix] += 1; ref = f"{prefix}{refs[prefix]}"
        X, Y = x * G, y * G
        extra = [("MPN", mpn)] if mpn else []
        s._inst(lid, symx, ref, value, X, Y, rot, fp, extra, dnp, fields, hide_val)
        parts.append((ref, value, fp or sx.propval(symx, "Footprint"), mpn, dnp, s.title, note))
        pos = collections.OrderedDict()
        for num, (px, py, pa, name, typ, unit) in sx.pins(symx).items():
            if num not in nets: raise SystemExit(f"{ref} ({libsym}) pin {num} '{name}' has no net")
            spec = nets[num]; net, opts = (spec, {}) if isinstance(spec, str) else spec
            dx, dy = rot_vec(px, -py, rot)
            sdx, sdy = rot_vec(-round(math.cos(math.radians(pa))), round(math.sin(math.radians(pa))), rot)
            key = (round(X + dx, 2), round(Y + dy, 2))
            if key in pos and pos[key][0] != net: raise SystemExit(f"{ref}: stacked pins disagree at {key}")
            pos[key] = (net, opts, (sdx, sdy))
            if net != "NC": expected[net].add((ref, num)); net_sheet.setdefault(net, s.title)
            pinnames[(ref, num)] = name
        buses = collections.defaultdict(list)
        for (tx, ty), (net, opts, (sdx, sdy)) in pos.items():
            if net == "NC": s.noconn(tx, ty); continue
            d = {(-1, 0): "L", (1, 0): "R", (0, -1): "U", (0, 1): "D"}[(sdx, sdy)]
            st = opts.get("stub", stub if d in "LR" else 1) * G
            ex, ey = tx + sdx * st, ty + sdy * st
            s.wire(tx, ty, ex, ey)
            if net in POWER and d in "UD" and not opts.get("glabel"): buses[(net, d, round(ey, 2))].append(ex)
            else: s.label(net, ex, ey, d, net in POWER, bool(opts.get("glabel")))
        for (net, d, ey), xs in buses.items():      # merge adjacent same-net vertical power pins onto one symbol
            xs.sort(); grp = [xs[0]]
            for xx in xs[1:] + [None]:
                if xx is not None and xx - grp[-1] <= G + 0.01: grp.append(xx); continue
                for a, b in zip(grp, grp[1:]): s.wire(a, ey, b, ey)
                for m in grp[1:-1]: s.junction(m, ey)
                s.power(net, grp[0], ey, d)
                grp = [xx]
        return ref

    # two-pin helpers (Device:R / C / FerriteBead_Small / Polyfuse all have pin 1 on top)
    def v(s, kind, value, x, y, top, bot, **kw):
        libsym, prefix, fp = TWO[kind]
        return s.part(libsym, prefix, value, x, y, {"1": top, "2": bot}, fp=kw.pop("fp", fp), stub=1, **kw)
    def h(s, kind, value, x, y, left, right, **kw):
        libsym, prefix, fp = TWO[kind]
        X, Y = x * G, y * G
        o = 2.2 if kind == "R" else 3.0
        f = {"Reference": (X, Y - o, 90, None), "Value": (X, Y + o + 0.2, 90, None)}
        return s.part(libsym, prefix, value, x, y, {"1": left, "2": right}, rot=90, fp=kw.pop("fp", fp), fields=f, stub=1, **kw)

    def write(s, global_nets):
        for net, x, y, d, fg, vert in s.labels:
            ang, just = {"L": (180, "right"), "R": (0, "left"), "U": (90, "left"), "D": (270, "right")}[d]
            if d in "UD" and not vert: ang, just = 0, "left"
            if True:   # all labels global: one net name = one net across every sheet, and boxes never overlap on 2.54 pitch
                s.items.append(f'(global_label "{net}" (shape passive) (at {x:.2f} {y:.2f} {ang}) (fields_autoplaced) (effects (font (size 1.27 1.27)) (justify {just}))'
                               f' (uuid {U()}) (property "Intersheetrefs" "${{INTERSHEET_REFS}}" (at {x:.2f} {y:.2f} 0) (effects (font (size 1.27 1.27)) hide)))')
            else:
                s.items.append(f'(label "{net}" (at {x:.2f} {y:.2f} {ang}) (fields_autoplaced) (effects (font (size 1.27 1.27)) (justify {just} bottom)) (uuid {U()}))')
        tb = (f'(title_block (title "BPEOS synth PCB - {s.title}") (date "2026-11-12") (rev "A0") '
              '(company "Kylian Delaplassette") (comment 1 "Net names = firmware bsp board.h") '
              '(comment 2 "Generated by gen_pcb_schematic.py - not yet built or verified on hardware"))')
        si = '(sheet_instances (path "/" (page "1")))' if s.page == 1 else ""
        out = (f'(kicad_sch (version 20230121) (generator eeschema)\n  (uuid {s.uuid})\n  (paper "{s.paper}")\n  {tb}\n'
               f'  (lib_symbols\n    ' + "\n    ".join(sx.dump(x, 2) for x in s.libs.values()) + '\n  )\n  ' + "\n  ".join(s.items) + f'\n  {si}\n)\n')
        open(os.path.join(OUT, s.fname), "w").write(out)

TWO = {"R": ("Device:R", "R", FP["R"]), "C": ("Device:C", "C", FP["C"]), "FB": ("Device:FerriteBead_Small", "FB", FP["FB"]),
       "F": ("Device:Polyfuse", "F", FP["F"])}

def box_symbol(lid, ref, left, right, width, hide_num=False):
    """Custom rectangular symbol. left/right: [(number, name, type) | None]."""
    name = lid.split(":")[1]
    n = max(len(left), len(right)); top = G * math.ceil((n + 1) / 2); bot = top - G * (n + 1); hw = width / 2; pl = 2 * G
    pins = []
    for side, lst in (("L", left), ("R", right)):
        for i, p in enumerate(lst):
            if p is None: continue
            y = top - G * (i + 1); x = -hw - pl if side == "L" else hw + pl
            pins.append(f'(pin {p[2]} line (at {x:.2f} {y:.2f} {0 if side == "L" else 180}) (length {pl}) (name "{p[1]}" {EFF.format("")}) (number "{p[0]}" {EFF.format("")}))')
    src = (f'(symbol "{lid}" (pin_names (offset 1.016)) (in_bom yes) (on_board yes)\n'
           f' (property "Reference" "{ref}" (at {-hw:.2f} {top + 1.27:.2f} 0) {EFF.format(" (justify left bottom)")})\n'
           f' (property "Value" "{name}" (at {-hw:.2f} {bot - 1.27:.2f} 0) {EFF.format(" (justify left top)")})\n'
           f' (property "Footprint" "" (at 0 0 0) {EFF.format(" hide")}) (property "Datasheet" "" (at 0 0 0) {EFF.format(" hide")})\n'
           f' (symbol "{name}_0_1" (rectangle (start {-hw:.2f} {top:.2f}) (end {hw:.2f} {bot:.2f}) (stroke (width 0.254) (type default)) (fill (type background))))\n'
           f' (symbol "{name}_1_1" {" ".join(pins)}))')
    custom_syms[lid] = sx.parse(src)

OLED_PINS = ["NC(GND)", "C2P", "C2N", "C1P", "C1N", "VBAT", "NC", "VSS", "VDD", "BS0", "BS1", "BS2", "CS#", "RES#", "D/C#",
             "R/W#", "E/RD#", "D0(SCL)", "D1(SDA)", "D2(SDAout)", "D3", "D4", "D5", "D6", "D7", "IREF", "VCOMH", "VCC", "VLSS", "NC(GND)"]
box_symbol("bpeos:OLED_SSD1306_0.96in_30P", "DS", [(str(i + 1), n, "passive") for i, n in enumerate(OLED_PINS)], [], 20.32)

# =====================================================================================================
root = Sheet("BPEOS_02_PCB.kicad_sch", "Top level", 1)
pwr = Sheet("power_usb.kicad_sch", "Power and USB", 2, "A4")
mcu = Sheet("mcu.kicad_sch", "MCU, clock, debug", 3)
aud = Sheet("audio.kicad_sch", "Audio: DAC, line out, speaker amp", 4)
midi = Sheet("midi.kicad_sch", "MIDI in", 5, "A4")
ui = Sheet("ui_storage.kicad_sch", "Display, controls, flash, expansion", 6)

# ---------------------------------------- POWER + USB (A4) ----------------------------------------
s = pwr
s.head("USB-C device port: 5 V in, USB 2.0 FS (USB-MIDI, DFU)", 8, 8)
s.part("Connector:USB_C_Receptacle_USB2.0_16P", "J", "USB-C 2.0", 16, 24, {
    "A4": "VBUS", "A9": "VBUS", "B4": "VBUS", "B9": "VBUS", "A5": "USB_CC1", "B5": "USB_CC2",
    "A6": "USB_DP", "B6": "USB_DP", "A7": "USB_DM", "B7": "USB_DM", "A8": "NC", "B8": "NC",
    "A1": "GND", "A12": "GND", "B1": "GND", "B12": "GND", "S1": "GND"},
    fp="Connector_USB:USB_C_Receptacle_HRO_TYPE-C-31-M-12", mpn="HRO TYPE-C-31-M-12")
s.v("R", "5k1", 36, 28, "USB_CC1", "GND", note="CC pull-down: identifies the board as a sink")
s.v("R", "5k1", 44, 28, "USB_CC2", "GND")
s.part("Power_Protection:USBLC6-2SC6", "U", "USBLC6-2SC6", 60, 24, {
    "1": "USB_DM", "6": "USB_DM", "3": "USB_DP", "4": "USB_DP", "5": "VBUS", "2": "GND"}, mpn="USBLC6-2SC6")
s.text("CC1/CC2 5k1 to GND = sink; works with C-to-C and A-to-C cables.\n"
       "USBLC6: route D+/D- through the package (pins 1-6, 3-4), at the connector.\n"
       "D+/D- to PA12/PA11 as a 90 ohm pair, no series resistors needed on the F446.", 8, 38)

s.head("5 V rail", 76, 8)
s.h("F", "0.75A PTC", 88, 16, "VBUS", "+5V", mpn="MF-NSMF075-2", note="hold 0.75 A")
s.v("C", "10u", 102, 20, "+5V", "GND", fp=FP["C0805"])
s.flag("VBUS", 78, 28); s.flag("+5V", 90, 28); s.flag("GND", 102, 30)
s.text("5 V budget: logic ~150 mA,\nspeaker amp up to ~300 mA at 1 W.", 76, 34)

s.head("3V3 digital: AP2112K-3.3", 8, 46)
s.part("Regulator_Linear:AP2112K-3.3", "U", "AP2112K-3.3", 22, 56, {
    "1": "+5V", "3": "+5V", "2": "GND", "4": "NC", "5": "+3V3"}, mpn="AP2112K-3.3TRG1")
s.v("C", "1u", 10, 68, "+5V", "GND"); s.v("C", "1u", 26, 68, "+3V3", "GND"); s.v("C", "10u", 32, 68, "+3V3", "GND", fp=FP["C0805"])

s.head("3V3 analog (DAC): LP5907-3.3", 40, 46)
s.h("FB", "600R@100MHz", 48, 53, "+5V", "+5VA", mpn="BLM18AG601SN1")
s.part("Regulator_Linear:LP5907MFX-3.3", "U", "LP5907MFX-3.3", 60, 58, {
    "1": "+5VA", "3": "+5VA", "2": "GND", "4": "NC", "5": "+3.3VA"}, mpn="LP5907MFX-3.3/NOPB")
s.v("C", "1u", 44, 70, "+5VA", "GND"); s.v("C", "1u", 62, 70, "+3.3VA", "GND")
s.flag("+5VA", 48, 76)
s.text("+3.3VA feeds only PCM5102A AVDD + CPVDD.", 8, 76)

# ---------------------------------------- MCU (A3) ----------------------------------------
s = mcu
s.head("STM32F446RET6 (LQFP-64): same MCU as the Nucleo, firmware moves by replacing bsp/", 8, 8)
NCp = "NC"
s.part("MCU_ST_STM32F4:STM32F446RETx", "U", "STM32F446RET6", 84, 58, {
    "1": "+3V3", "19": "+3V3", "32": "+3V3", "48": "+3V3", "64": "+3V3", "13": "VDDA",
    "12": "GND", "18": "GND", "31": "GND", "47": "GND", "63": "GND",
    "7": "NRST", "60": "BOOT0", "5": "HSE_IN", "6": "HSE_OUT", "30": "VCAP1",
    "14": "POT_CUTOFF", "15": "POT_RESO", "16": "CON_TX", "17": "CON_RX", "20": "POT_ENV",
    "21": "EXP_SCK", "22": "EXP_MISO", "23": "EXP_MOSI", "41": "TRACE_RENDER", "42": "MIDI_TX", "43": "MIDI_RX",
    "44": "USB_DM", "45": "USB_DP", "46": "SWDIO", "49": "SWCLK", "50": NCp,
    "26": "POT_VOL", "27": "EXP_RST", "28": "QSPI_CLK", "55": "SWO", "56": NCp, "57": NCp, "58": "QSPI_NCS", "59": "OLED_RST",
    "61": "I2C_SCL", "62": "I2C_SDA", "29": NCp, "33": "I2S_LRCK_M", "34": "I2S_BCK_M", "35": "DAC_XSMT", "36": "I2S_DIN_M",
    "8": "BTN_UP", "9": "BTN_SEL", "10": "BTN_DOWN", "11": "BTN_BACK", "24": "EXP_CS", "25": "EXP_INT",
    "37": NCp, "38": "LED_STATUS", "39": "AMP_EN", "40": "QSPI_IO0", "51": "QSPI_IO1", "52": NCp, "53": NCp,
    "2": NCp, "3": NCp, "4": NCp, "54": NCp}, mpn="STM32F446RET6")

s.head("Decoupling: one 100n per VDD pin, at the pin", 8, 14)
for i in range(4): s.v("C", "100n", 12 + 6 * i, 22, "+3V3", "GND")
s.v("C", "4u7", 36, 22, "+3V3", "GND")
s.v("C", "4u7", 46, 22, "VCAP1", "GND", note="VCAP_1: low-ESR ceramic, at pin 30")
s.h("FB", "600R@100MHz", 16, 34, "+3V3", "VDDA", mpn="BLM18AG601SN1")
s.v("C", "1u", 30, 38, "VDDA", "GND"); s.v("C", "100n", 36, 38, "VDDA", "GND")
s.flag("VDDA", 42, 36)
s.text("VDDA is also the ADC reference on the 64-pin part (VREF+ is bonded to VDDA):\nthe pots are fed from VDDA.", 8, 44)

s.head("HSE: 8 MHz crystal", 8, 50)
s.part("Device:Crystal_GND24", "Y", "8MHz CL=10pF", 26, 60, {"1": "HSE_IN", "3": "HSE_OUT", "2": "GND", "4": "GND"},
       fp="Crystal:Crystal_SMD_3225-4Pin_3.2x2.5mm", mpn="8 MHz 3225 CL 10 pF +/-20 ppm")
s.v("C", "12p", 12, 70, "HSE_IN", "GND"); s.v("C", "12p", 36, 70, "HSE_OUT", "GND")
s.text("Firmware: clear HSEBYP (the Nucleo fed a clock, this is a crystal).\n"
       "PLL settings unchanged: 8 MHz -> 168 MHz, 48 MHz USB, PLLI2S 48 kHz.\n"
       "Load caps = 2 x (CL - ~4 pF stray).", 8, 76)

s.head("Reset / boot", 8, 86)
s.part("Switch:SW_Push", "SW", "RESET", 20, 94, {"1": "NRST", "2": "GND"}, fp="Button_Switch_SMD:SW_SPST_TL3342", mpn="TL3342", stub=1)
s.v("C", "100n", 32, 96, "NRST", "GND")
s.part("Switch:SW_Push", "SW", "BOOT (DFU)", 48, 94, {"1": "+3V3", "2": "BOOT0"}, fp="Button_Switch_SMD:SW_SPST_TL3342", mpn="TL3342", stub=1)
s.v("R", "10k", 60, 96, "BOOT0", "GND")
s.v("R", "10k", 70, 96, "QSPI_CLK", "GND", note="PB2 is BOOT1: must read low at reset")
s.text("Hold BOOT, tap RESET -> ROM bootloader -> USB DFU on the USB-C port.\n"
       "PB2 = BOOT1 doubles as QSPI_CLK: the 10k pull-down keeps it low at reset.", 8, 103)

s.head("Debug: STDC14 = SWD + console UART in one cable (STLINK-V3MINIE)", 112, 8)
s.part("Connector:Conn_ST_STDC14", "J", "STDC14", 128, 28, {
    "1": "NC", "2": "NC", "3": "+3V3", "4": "SWDIO", "5": "GND", "7": "GND", "6": "SWCLK", "8": "SWO", "9": "NC", "10": "NC",
    "11": "GND", "12": "NRST", "13": "CON_RX", "14": "CON_TX"},
    fp="Connector_PinHeader_1.27mm:PinHeader_2x07_P1.27mm_Vertical_SMD", mpn="Samtec FTSH-107-01-L-DV-K-A")
s.text("Pin 13 (probe TX) -> PA3 USART2_RX; pin 14 (probe RX) <- PA2 USART2_TX.\n"
       "make flash / make term stay as they are: the console is still a ttyACM port.", 112, 40)

s.head("I2S source termination: place at the MCU pins", 112, 48)
for i, n in enumerate(("LRCK", "BCK", "DIN")):
    s.h("R", "33R", 130, 54 + 5 * i, f"I2S_{n}_M", f"I2S_{n}")

s.head("Status LED, test points", 112, 72)
s.h("R", "1k", 126, 78, "LED_STATUS", "LED_A")
s.part("Device:LED", "D", "green", 142, 78, {"2": "LED_A", "1": "GND"}, rot=180, fp=FP["LED"], stub=1)
s.part("Connector:TestPoint", "TP", "TRACE", 116, 88, {"1": "TRACE_RENDER"}, fp=FP["TP"])
s.part("Connector:TestPoint", "TP", "MIDI_TX", 130, 88, {"1": "MIDI_TX"}, fp=FP["TP"])
s.part("Connector:TestPoint", "TP", "GND", 144, 88, {"1": "GND"}, fp=FP["TP"])
s.text("LED moved PA5 -> PC7 (PA5 is now EXP_SCK). TRACE = PA8.\nMIDI_TX = PA9 (USART1_TX), reserved for a MIDI OUT.", 112, 93)

# ---------------------------------------- AUDIO (A3) ----------------------------------------
s = aud
s.head("DAC: PCM5102A, I2S slave, PLL from BCK (SCK grounded), 2.1 Vrms ground-centred out", 8, 8)
gl = {"glabel": True}
s.part("Audio:PCM5102A", "U", "PCM5102A", 40, 34, {
    "1": ("+3.3VA", gl), "8": ("+3.3VA", gl), "20": ("+3V3", gl), "3": "GND", "9": "GND", "19": "GND",
    "15": "I2S_LRCK", "13": "I2S_BCK", "14": "I2S_DIN", "12": "GND", "11": "GND", "10": "GND", "16": "GND", "17": "DAC_XSMT",
    "2": "DAC_CAPP", "4": "DAC_CAPM", "5": "DAC_VNEG", "18": "DAC_LDOO", "6": "DAC_OUTL", "7": "DAC_OUTR"}, mpn="PCM5102APWR")
s.v("R", "10k", 12, 46, "DAC_XSMT", "GND", note="DAC muted until firmware drives PB14 high")
s.h("C", "2u2", 70, 26, "DAC_CAPP", "DAC_CAPM", note="charge-pump flying cap")
s.v("C", "2u2", 62, 46, "DAC_VNEG", "GND"); s.v("C", "2u2", 74, 46, "DAC_LDOO", "GND")
for i, (net, val) in enumerate((("+3.3VA", "10u"), ("+3.3VA", "100n"), ("+3.3VA", "10u"), ("+3.3VA", "100n"), ("+3V3", "10u"), ("+3V3", "100n"))):
    s.v("C", val, 12 + 6 * i + 2 * (i // 2), 60, net, "GND", fp=FP["C0805"] if val == "10u" else FP["C"])
s.text("Supply caps: 10u + 100n at each of AVDD (pin 8), CPVDD (pin 1), DVDD (pin 20).\n"
       "FLT / DEMP / FMT low = normal filter, no de-emphasis, I2S format (same as the breakout).\n"
       "XSMT has a 10k pull-down: soft-muted through reset and DFU. Firmware raises PB14 once I2S runs.", 8, 66)

s.head("Line out", 92, 8)
s.h("R", "470R", 106, 16, "DAC_OUTL", "LINE_L"); s.v("C", "2n2 C0G", 118, 22, "LINE_L", "GND")
s.h("R", "470R", 106, 32, "DAC_OUTR", "LINE_R"); s.v("C", "2n2 C0G", 118, 38, "LINE_R", "GND")
s.part("Connector_Audio:AudioJack3", "J", "LINE OUT 3.5mm", 136, 26, {"T": "LINE_L", "R": "LINE_R", "S": "GND"},
       fp="Connector_Audio:Jack_3.5mm_CUI_SJ1-3523N_Horizontal", mpn="CUI SJ1-3523N")
s.text("470R + 2n2 = TI's recommended output filter. No DC-blocking caps.\n"
       "Line level only (min load 1k): it will not drive headphones.", 92, 46)

s.head("Speaker amp (optional block): PAM8302A mono class-D, 5 V, 8 ohm", 8, 76)
s.h("R", "10k", 18, 84, "LINE_L", "AMP_MIX"); s.h("R", "10k", 18, 90, "LINE_R", "AMP_MIX")
s.v("R", "470R", 32, 98, "AMP_MIX", "GND")
s.h("C", "1u", 46, 84, "AMP_MIX", "AMP_INP"); s.h("C", "1u", 46, 92, "GND", "AMP_INN")
s.part("Amplifier_Audio:PAM8302AAS", "U", "PAM8302A", 72, 90, {
    "1": "AMP_EN", "2": "NC", "3": "AMP_INP", "4": "AMP_INN", "5": "AMP_OUTP", "8": "AMP_OUTN", "6": "+5V_AMP", "7": "GND"},
    fp="Package_SO:SOIC-8_3.9x4.9mm_P1.27mm", mpn="PAM8302AASCR")
s.v("R", "100k", 54, 102, "AMP_EN", "GND", note="amp off until firmware enables it")
s.h("FB", "120R 2A", 94, 82, "+5V", "+5V_AMP", mpn="BLM18PG121SN1")
s.v("C", "10u", 106, 90, "+5V_AMP", "GND", fp=FP["C0805"]); s.v("C", "100n", 114, 90, "+5V_AMP", "GND")
s.flag("+5V_AMP", 128, 82)
s.h("FB", "120R 2A", 94, 100, "AMP_OUTP", "SPK_P", mpn="BLM18PG121SN1"); s.h("FB", "120R 2A", 94, 106, "AMP_OUTN", "SPK_N", mpn="BLM18PG121SN1")
s.v("C", "220p", 122, 90, "SPK_P", "GND"); s.v("C", "220p", 130, 90, "SPK_N", "GND")
s.part("Connector_Generic:Conn_01x02", "J", "SPEAKER 8R", 112, 102, {"1": "SPK_P", "2": "SPK_N"},
       fp="Connector_JST:JST_PH_B2B-PH-K_1x02_P2.00mm_Vertical", mpn="JST B2B-PH-K-S")
s.text("L+R summed and attenuated (10k / 10k / 470R = x0.086) ahead of the fixed 24 dB gain: net ~x1.4,\n"
       "so a 2.1 Vrms full-scale signal just reaches clipping (~1 W into 8 ohm).\n"
       "Line-out-only build: leave the amp, its ferrites and the speaker header unpopulated.", 62, 70)

# ---------------------------------------- MIDI (A4) ----------------------------------------
s = midi
s.head("MIDI IN: DIN-5 -> 6N138 -> USART1_RX PA10, 31250 baud (as on the breadboard)", 8, 8)
s.part("Connector:DIN-5_180degree", "J", "MIDI IN DIN-5", 22, 26, {"4": "MIDI_SRC", "5": "MIDI_K", "1": "NC", "2": "NC", "3": "NC"},
       mpn="CUI SDS-50J", note="footprint: take from the socket datasheet")
s.h("R", "220R", 42, 18, "MIDI_SRC", "MIDI_A")
s.part("Device:D", "D", "1N4148W", 42, 30, {"1": "MIDI_A", "2": "MIDI_K"}, fp=FP["D"], mpn="1N4148W", stub=1)
s.part("Isolator:6N138", "U", "6N138", 66, 26, {
    "1": "NC", "2": "MIDI_A", "3": "MIDI_K", "4": "NC", "8": "+5V", "7": "OPTO_VB", "6": "MIDI_RX", "5": "GND"},
    fp="Package_DIP:DIP-8_W7.62mm", mpn="6N138")
s.v("R", "1k", 84, 22, "+3V3", "MIDI_RX"); s.v("R", "4k7", 94, 30, "OPTO_VB", "GND"); s.v("C", "100n", 104, 22, "+5V", "GND")
s.text("DIN pin 2 (shield) is left open on a MIDI IN (no ground loop). Pins 1 and 3 unused.\n"
       "6N138 on 5 V; open-collector output pulled to 3V3, so PA10 only sees 0 / 3.3 V.\n"
       "DIP-8 footprint so the parts you already have drop in. No copper under the opto\n"
       "between its input and output sides.", 8, 42)

# ---------------------------------------- UI + STORAGE (A3) ----------------------------------------
s = ui
s.head("OLED: bare 0.96in SSD1306 panel, I2C mode, internal charge pump", 8, 8)
on = {str(i): "GND" for i in (1, 8, 10, 12, 13, 15, 16, 17, 21, 22, 23, 24, 25, 29, 30)}
on.update({"2": "OLED_C2P", "3": "OLED_C2N", "4": "OLED_C1P", "5": "OLED_C1N", "6": "+3V3", "7": "NC", "9": "+3V3", "11": "+3V3",
           "14": "OLED_RST", "18": "I2C_SCL", "19": "I2C_SDA", "20": "I2C_SDA", "26": "OLED_IREF", "27": "OLED_VCOMH", "28": "OLED_VCC"})
s.part("bpeos:OLED_SSD1306_0.96in_30P", "DS", "SSD1306 128x64 panel", 46, 36, on, fp="Display:OLED-128O064D",
       mpn="0.96in SSD1306 panel, 30-pin 0.7 mm FPC", note="check pin order + pitch against YOUR panel's datasheet")
s.h("C", "1u", 18, 18, "OLED_C2P", "OLED_C2N"); s.h("C", "1u", 18, 24, "OLED_C1P", "OLED_C1N")
s.v("R", "390k", 10, 34, "OLED_IREF", "GND"); s.v("C", "2u2", 20, 34, "OLED_VCOMH", "GND")
s.v("C", "2u2", 10, 46, "OLED_VCC", "GND", note="rated >= 16 V"); s.v("C", "1u", 20, 46, "+3V3", "GND")
s.v("R", "2k2", 60, 18, "+3V3", "I2C_SCL"); s.v("R", "2k2", 70, 18, "+3V3", "I2C_SDA")
s.v("R", "10k", 60, 32, "+3V3", "OLED_RST"); s.v("C", "100n", 70, 34, "OLED_RST", "GND")
s.part("Connector_Generic:Conn_01x04", "J", "OLED module (fallback)", 72, 46, {"1": "GND", "2": "+3V3", "3": "I2C_SCL", "4": "I2C_SDA"},
       fp="Connector_PinHeader_2.54mm:PinHeader_1x04_P2.54mm_Vertical", dnp=True, note="DNP: fit a 4-pin module here if the bare panel gives trouble")
s.text("BS[2:0] = 010 -> I2C. D/C# low -> address 0x3C (same as the module). D1 + D2 tied = SDA.\n"
       "RES#: 10k / 100n gives a power-on reset with no firmware change; PB7 can also pulse it.\n"
       "The I2C pull-ups now live on this board (the module used to carry them).", 8, 56)

s.head("Expansion header: SPI1 + 3 GPIO (W5500 Ethernet stretch goal)", 8, 70)
s.part("Connector_Generic:Conn_02x05_Odd_Even", "J", "EXPANSION", 30, 82, {
    "1": "+3V3", "2": "+5V", "3": "GND", "4": "GND", "5": "EXP_SCK", "6": "EXP_MOSI", "7": "EXP_MISO", "8": "EXP_CS",
    "9": "EXP_INT", "10": "EXP_RST"}, fp="Connector_PinHeader_2.54mm:PinHeader_2x05_P2.54mm_Vertical")
s.text("SPI1: PA5 SCK, PA6 MISO, PA7 MOSI. PC4 CS, PC5 INT, PB1 RST.", 8, 90)

s.head("Flash: W25Q128JV on QUADSPI bank 1, dual-SPI", 86, 8)
s.part("Memory_Flash:W25Q128JVS", "U", "W25Q128JVSIQ", 114, 26, {
    "1": "QSPI_NCS", "6": "QSPI_CLK", "5": "QSPI_IO0", "2": "QSPI_IO1", "3": "FLASH_IO2", "7": "FLASH_IO3", "8": "+3V3", "4": "GND"},
    mpn="W25Q128JVSIQ")
s.v("R", "10k", 90, 18, "+3V3", "QSPI_NCS"); s.v("R", "10k", 126, 20, "+3V3", "FLASH_IO2"); s.v("R", "10k", 136, 20, "+3V3", "FLASH_IO3")
s.v("C", "100n", 146, 20, "+3V3", "GND")
s.text("The LQFP-64 has no QUADSPI_BK1_IO2 pin, so IO2 / IO3 are parked high (10k each).\n"
       "Dual-SPI is still several MB/s: plenty for samples and profiles.", 86, 36)

s.head("Pots (10k lin, fed from VDDA) and buttons (to GND, internal pull-ups)", 86, 46)
for i, n in enumerate(("CUTOFF", "RESO", "ENV", "VOL")):
    x = 98 + 17 * i
    s.part("Device:R_Potentiometer", "RV", f"10k {n}", x, 56, {"3": "VDDA", "1": "GND", "2": f"POT_{n}"}, rot=180,
           fp="Potentiometer_THT:Potentiometer_Alps_RK09K_Single_Vertical", mpn="Alps RK09K 10k lin")
    s.v("C", "100n", x - 6, 68, f"POT_{n}", "GND")
for i, n in enumerate(("UP", "DOWN", "SEL", "BACK")):
    s.part("Switch:SW_Push", "SW", n, 98 + 17 * i, 82, {"1": f"BTN_{n}", "2": "GND"}, fp="Button_Switch_THT:SW_PUSH_6mm", stub=1)
s.text("CUTOFF (PA0), UP (PC0), DOWN (PC2) are the pins the firmware already uses.\n"
       "New: RESO PA1, ENV PA4, VOL PB0, SEL PC1, BACK PC3. 100n at each ADC pin.\n"
       "Check the pot's pin 1 / 3 sense so clockwise = up.", 86, 88)

# ---------------------------------------- ROOT ----------------------------------------
s = root
s.text("BPEOS synth: custom PCB, rev A0", 8, 8, 3.0, True)
s.text("STM32F446RET6 + PCM5102A + W25Q128 + SSD1306 panel + DIN MIDI on one USB-C powered board.\n"
       "Same MCU, same pins and same net names as the NUCLEO-F446RE breadboard build: the firmware port is a new bsp/ folder.", 8, 13, 1.6)
for i, sh in enumerate(sheets[1:]):
    x, y, w, h = (8 + 30 * i) * G, 24 * G, 26 * G, 10 * G
    s.items.append(f'(sheet (at {x:.2f} {y:.2f}) (size {w:.2f} {h:.2f}) (fields_autoplaced) (stroke (width 0.1524) (type solid)) (fill (color 0 0 0 0.0000)) (uuid {sh.symuuid})\n'
                   f'  (property "Sheetname" "{sh.title}" (at {x:.2f} {y - 0.7:.2f} 0) (effects (font (size 1.27 1.27)) (justify left bottom)))\n'
                   f'  (property "Sheetfile" "{sh.fname}" (at {x:.2f} {y + h + 0.6:.2f} 0) (effects (font (size 1.27 1.27)) (justify left top)))\n'
                   f'  (instances (project "{PROJECT}" (path "/{ROOT}" (page "{sh.page}")))))')
T = 1.6
s.text("POWER TREE", 8, 42, 2.0, True)
s.text("USB-C VBUS 5 V -> PTC 0.75 A -> +5V\n"
       "+5V -> AP2112K -> +3V3  (MCU, flash, OLED, DAC DVDD)\n"
       "+3V3 -> ferrite -> VDDA  (MCU analog, ADC ref, pots)\n"
       "+5V -> ferrite -> LP5907 -> +3.3VA  (DAC AVDD, CPVDD)\n"
       "+5V -> ferrite -> +5V_AMP  (speaker amp)\n"
       "+5V -> 6N138 VCC", 8, 46, T)
s.text("CLOCKS", 8, 62, 2.0, True)
s.text("8 MHz crystal -> PLL -> 168 MHz SYSCLK, 48 MHz USB\n"
       "PLLI2S -> 48 kHz I2S2, BCK 3.072 MHz; DAC PLL locks to BCK", 8, 66, T)
s.text("FIRMWARE PORT: new bsp/ folder, app/ and drivers/ untouched", 8, 74, 2.0, True)
s.text("1. bsp_clock.c: HSE crystal instead of bypass (drop HSEBYP).\n"
       "2. board.h: LED PA5 -> PC7. Every signal already wired keeps its pin.\n"
       "3. Once I2S runs: PB14 high (unmute DAC), PC8 high (speaker amp on).\n"
       "4. Later: new pots / buttons, PB7 OLED reset, USB (TinyUSB) on PA11 / PA12.", 8, 78, T)
s.text("LAYOUT", 8, 90, 2.0, True)
s.text("4-layer: signal / GND / 3V3 / signal, one unbroken GND plane.\n"
       "DAC, LP5907 and line jack in one corner; class-D amp and USB at the far edge.\n"
       "Crystal, VCAP and VDD caps tight to the MCU; 33R I2S resistors at the MCU.", 8, 94, T)
s.text("MCU PIN MAP    (* = new or moved vs the Nucleo build)", 78, 42, 2.0, True)
s.text("PA0   POT_CUTOFF   ADC1_IN0\nPA1   POT_RESO   ADC1_IN1   *\nPA2   CON_TX   USART2\nPA3   CON_RX   USART2\nPA4   POT_ENV   ADC1_IN4   *\n"
       "PA5   EXP_SCK   SPI1   *\nPA6   EXP_MISO   SPI1   *\nPA7   EXP_MOSI   SPI1   *\nPA8   TRACE_RENDER\nPA9   MIDI_TX   reserved   *\n"
       "PA10  MIDI_RX   USART1\nPA11  USB_DM   OTG_FS   *\nPA12  USB_DP   OTG_FS   *\nPA13  SWDIO\nPA14  SWCLK", 78, 46, T)
s.text("PB0   POT_VOL   ADC1_IN8   *\nPB1   EXP_RST   *\nPB2   QSPI_CLK   (= BOOT1)\nPB3   SWO   *\nPB6   QSPI_NCS\nPB7   OLED_RST   *\n"
       "PB8   I2C_SCL   I2C1\nPB9   I2C_SDA   I2C1\nPB12  I2S_LRCK   I2S2_WS\nPB13  I2S_BCK   I2S2_CK\nPB14  DAC_XSMT   *\nPB15  I2S_DIN   I2S2_SD", 106, 46, T)
s.text("PC0   BTN_UP\nPC1   BTN_SEL   *\nPC2   BTN_DOWN\nPC3   BTN_BACK   *\nPC4   EXP_CS   *\nPC5   EXP_INT   *\nPC7   LED_STATUS   *\n"
       "PC8   AMP_EN   *\nPC9   QSPI_IO0\nPC10  QSPI_IO1\nPH0 / PH1   HSE crystal   *\n\nUnused: PA15 PB4 PB5 PB10 PC6\nPC11 PC12 PC13-15 PD2", 134, 46, T)

# ---------------------------------------- write ----------------------------------------
os.makedirs(OUT, exist_ok=True)
cnt = collections.Counter(n for sh in sheets for n in sh.nets)
global_nets = {n for n, c in cnt.items() if c > 1} | POWER
for sh in sheets: sh.write(global_nets)
json.dump({k: sorted(v) for k, v in expected.items()}, open(os.path.join(OUT, "expected_nets.json"), "w"), indent=0)

key = lambda r: (r.rstrip("0123456789"), int(r[len(r.rstrip("0123456789")):]))
grp = collections.OrderedDict()
for ref, value, fp, mpn, dnp, sheet, note in sorted(parts, key=lambda p: key(p[0])):
    grp.setdefault((value, fp, mpn, dnp), []).append(ref)
with open(os.path.join(OUT, "bom.csv"), "w", newline="") as f:
    w = csv.writer(f); w.writerow(["Qty", "Refs", "Value", "Footprint", "MPN / spec", "DNP"])
    for (value, fp, mpn, dnp), rs in grp.items(): w.writerow([len(rs), " ".join(rs), value, fp, mpn, "DNP" if dnp else ""])
json.dump([dict(zip(("ref", "value", "fp", "mpn", "dnp", "sheet", "note"), p)) for p in parts], open(os.path.join(OUT, "parts.json"), "w"), indent=0)
val = {p[0]: p[1] for p in parts}
order = [sh.title for sh in sheets]
with open(os.path.join(OUT, "NETLIST.md"), "w") as f:
    f.write("# BPEOS synth PCB rev A0: net list\n\nGenerated from the schematic. Tick a net once it is routed / checked. `U4` is the STM32.\n")
    for title in order[1:]:
        nets = sorted(n for n, t_ in net_sheet.items() if t_ == title and n not in POWER)
        if not nets: continue
        f.write(f"\n## {title}\n")
        for n in nets:
            pins = sorted(expected[n], key=lambda rp: (key(rp[0]), rp[1]))
            def fmt(r, p):
                nm = pinnames.get((r, p), "")
                return f"{r}-{p} [{nm}]" if nm and nm != "~" and not r.startswith(("R", "C", "FB", "F", "TP")) or r.startswith("RV") else f"{r} {val[r]}"
            f.write(f"- [ ] **{n}**: " + ", ".join(dict.fromkeys(fmt(r, p) for r, p in pins)) + "\n")
    f.write("\n## Power rails\n")
    for n in sorted(POWER):
        pins = sorted(expected[n], key=lambda rp: (key(rp[0]), rp[1]))
        f.write(f"- [ ] **{n}**: " + ", ".join(dict.fromkeys(f"{r}-{p}" if not r.startswith(("R", "C", "FB", "F", "TP")) or r.startswith("RV") else f"{r} {val[r]}" for r, p in pins)) + "\n")
print("sheets", len(sheets), "parts", len(parts), "nets", len(expected), "global", len(global_nets))
