"""The drONE tutorial: chapters, steps, captions (German), camera, cursor and plugin events.
Writes script.json for drone_tutorial (plugin side) and tutorial_comp.py (picture side)."""
import json, sys

FULL = [0, 0, 960, 798]; FULLFX = [0, 0, 960, 670]
BAR = [150, 0, 820, 60]; INFO = [520, 730, 440, 68]
LEFT = [20, 40, 300, 370]; SCOPE = [318, 40, 325, 370]; RIGHT = [643, 40, 297, 370]
DECK = [20, 400, 920, 250]; DECKKEYS = [20, 400, 920, 398]; KEYS = [0, 640, 960, 158]
FXSCOPE = [20, 40, 334, 370]; FXPROC = [354, 40, 586, 370]; FXDECK = [20, 400, 920, 250]

chapters = []          # (title, [steps])
def chapter(title, steps): chapters.append((title, steps))
def step(dur, text, cam, ev=(), cur=(), inst="synth", hl=None):
    return dict(dur=dur, text=text, cam=cam, ev=list(ev), cur=list(cur), inst=inst, hl=hl)
def E(t, type, **kw): d = dict(t=t, type=type); d.update(kw); return d
def K(t, target, click=False, drag=None): return dict(t=t, to=target, click=click, drag=drag)

PAD = [48, 55, 62, 63, 70]
# ---------------------------------------------------------------------------------------------- drONE
chapter("Überblick", [
    step(6.5, "drONE ist ein Instrument für Flächen, Drones und Texturen.\nOben die Presets, in der Mitte Hauptregler und Oszilloskop,\nunten die Seiten mit allen Details und die Klaviatur.", FULL,
         ev=[E(0, "program", n=3), E(0.1, "on", n=PAD, vel=84), E(0.2, "page", name="OSC A")]),
    step(4.5, "Fahr mit der Maus über einen Regler:\ndie Info-Leiste unten erklärt, was er tut.", INFO,
         ev=[E(1.2, "info", title="Grain size", text="Length of each grain. Short = grainy texture, long = smooth pads.")], cur=[K(0.3, "knob:gSize")]),
])
chapter("Presets", [
    step(5.0, "Klick auf den Presetnamen öffnet den Browser:\nKategorien, Suche, Tags und Favoriten.", BAR, ev=[E(1.6, "browser", open=True)], cur=[K(0.4, "rect:330,10,250,22", click=True)]),
    step(5.0, "Ein Klick lädt ein Preset, der Stern merkt es als Favorit,\nRANDOM schlägt etwas Neues vor.", FULL,
         ev=[E(1.6, "load", n=13), E(4.2, "browser", open=False)], cur=[K(0.6, "xy:300,240", click=True)]),
    step(5.5, "A und B sind zwei Speicher zum Vergleichen.\nUNDO und REDO nehmen jeden Schritt zurück.", BAR,
         ev=[E(1.0, "ab", slot=1), E(1.4, "ramp", id="cutoff", to=3500, dur=1.5), E(3.6, "ab", slot=0)],
         cur=[K(0.4, "btn:B", click=True), K(3.0, "btn:A", click=True), K(4.4, "btn:UNDO")]),
    step(5.5, "DICE würfelt einen neuen Klang. Unter LOCKS sperrst du,\nwas bleiben soll, zum Beispiel Textur und Spektral.", BAR,
         ev=[E(0.5, "lock", n=2, on=True), E(0.5, "lock", n=3, on=True), E(2.4, "txn"), E(2.5, "dice"), E(5.3, "undo")],
         cur=[K(0.3, "btn:LOCKS", click=True), K(1.8, "btn:DICE", click=True)]),
])
chapter("Hauptregler und ONE", [
    step(5.5, "Die zwölf Hauptregler formen den Grundklang.\nWAVE morpht die Wellenform, TONE öffnet den Filter.", LEFT,
         ev=[E(0.6, "ramp", id="waveA", to=0.85, dur=2.0), E(2.8, "ramp", id="cutoff", to=2600, dur=2.0)],
         cur=[K(0.3, "knob:waveA", drag=(0, -30)), K(2.6, "knob:cutoff", drag=(0, -30))]),
    step(5.0, "Rechts die Textur: GRAIN, HARMONY, SHIMMER und der Raum.", RIGHT,
         ev=[E(0.6, "ramp", id="shimmer", to=0.75, dur=2.0), E(2.8, "ramp", id="mix", to=0.8, dur=1.8)],
         cur=[K(0.3, "knob:shimmer", drag=(0, -30)), K(2.6, "knob:mix", drag=(0, -30))]),
    step(6.0, "ONE ist der Charakter-Regler: vom rohen Synth zur Grain-Wolke.\nDas Oszilloskop zeigt den Ausgang (gelb) und das Spectral Gate (blau).", SCOPE,
         ev=[E(0.6, "ramp", id="one", to=0.95, dur=3.0)], cur=[K(0.3, "knob:one", drag=(0, -40))]),
    step(5.0, "RUN/STOP friert den Klang ein, HOLD macht den Hall unendlich.", SCOPE,
         ev=[E(1.0, "param", id="freeze", v=1), E(3.8, "param", id="freeze", v=0)], cur=[K(0.4, "btn:RUN/STOP", click=True), K(3.4, "btn:RUN/STOP", click=True)]),
])
chapter("Klangquellen", [
    step(5.5, "Die Seiten unten zeigen jedes Modul im Detail.\nOSC A: Wellenform, Oktave, Unison und Detune.", DECK,
         ev=[E(0.6, "page", name="OSC A"), E(1.4, "ramp", id="unisonA", to=5, dur=1.5), E(3.0, "ramp", id="detuneA", to=0.6, dur=1.8)],
         cur=[K(0.2, "btn:OSC A", click=True), K(1.2, "knob:unisonA", drag=(0, -25)), K(2.8, "knob:detuneA", drag=(0, -25))]),
    step(6.0, "Eigene Klänge: eine Audiodatei einfach auf das Plugin ziehen.\nSie wird zum Sample-Oszillator, START wählt die Stelle.", DECK,
         ev=[E(0.3, "page", name="SAMPLE"), E(2.2, "sample"), E(3.6, "ramp", id="smpStart", to=0.35, dur=1.8)],
         cur=[K(0.2, "btn:SAMPLE", click=True), K(0.9, "xy:980,560"), K(2.0, "xy:200,560", click=True), K(3.4, "knob:smpStart", drag=(0, -25))]),
])
chapter("Filter und Hüllkurven", [
    step(5.0, "FILTER: Cutoff und Resonanz, dazu Hüllkurve und LFO.", DECK,
         ev=[E(0.3, "page", name="FILTER"), E(1.0, "ramp", id="cutoff", to=900, dur=1.5), E(2.6, "ramp", id="reso", to=0.55, dur=1.8)],
         cur=[K(0.2, "btn:FILTER", click=True), K(0.9, "knob:cutoff", drag=(0, 25)), K(2.5, "knob:reso", drag=(0, -25))]),
    step(6.0, "Hüllkurven stellst du grafisch an den Punkten oder mit den Reglern ein.\nCURVE macht die Segmente weicher oder härter.", DECK,
         ev=[E(0.3, "page", name="AMP ENV"), E(1.2, "ramp", id="attack", to=2.2, dur=1.6), E(3.2, "ramp", id="ampCurve", to=0.8, dur=1.8)],
         cur=[K(0.2, "btn:AMP ENV", click=True), K(1.0, "xy:110,560", drag=(40, 0)), K(3.0, "knob:ampCurve", drag=(0, -25))]),
])
chapter("Akkorde und Arpeggiator", [
    step(6.5, "CHORD lässt eine Taste einen ganzen Akkord spielen,\nARP zerlegt ihn im Songtempo.", DECKKEYS,
         ev=[E(0, "off"), E(0.1, "program", n=18), E(0.3, "page", name="ARP/VOICE"), E(1.0, "param", id="chordMode", v=4),
             E(1.6, "param", id="arpOn", v=1), E(1.6, "param", id="arpRate", v=5), E(1.6, "param", id="arpMode", v=2), E(2.0, "on", n=[57], vel=100)],
         cur=[K(0.2, "btn:ARP/VOICE", click=True), K(0.9, "combo:CHORD"), K(1.5, "btn:ARP", click=True), K(2.0, "xy:520,740", click=True)]),
    step(5.0, "Wechsel die Taste, der Akkord wandert mit.", DECKKEYS,
         ev=[E(0.4, "off"), E(0.5, "on", n=[53], vel=100), E(2.5, "off"), E(2.6, "on", n=[60], vel=100)],
         cur=[K(0.3, "xy:470,740", click=True), K(2.4, "xy:560,740", click=True)]),
    step(5.0, "VOICE MODE Mono oder Legato mit GLIDE für gleitende Linien.", DECK,
         ev=[E(0.2, "param", id="arpOn", v=0), E(0.2, "off"), E(0.6, "param", id="voiceMode", v=2), E(0.8, "param", id="chordMode", v=0),
             E(1.0, "ramp", id="glide", to=0.4, dur=1.0), E(1.4, "on", n=[60], vel=96), E(2.4, "on", n=[67], vel=96), E(3.4, "on", n=[63], vel=96)],
         cur=[K(0.4, "combo:VOICE MODE"), K(1.0, "knob:glide", drag=(0, -25))]),
])
chapter("Textur: Grain und Harmony", [
    step(5.5, "GRAIN zerlegt den Klang in kleine Körner.\nKurze Körner klingen körnig, lange weich.", DECK,
         ev=[E(0, "off"), E(0, "param", id="voiceMode", v=0), E(0.1, "program", n=12), E(0.3, "on", n=PAD, vel=84), E(0.3, "page", name="GRAIN"),
             E(1.2, "ramp", id="gSize", to=60, dur=1.8), E(3.2, "ramp", id="posScatter", to=0.8, dur=1.8)],
         cur=[K(0.2, "btn:GRAIN", click=True), K(1.0, "knob:gSize", drag=(0, 25)), K(3.0, "knob:posScatter", drag=(0, -25))]),
    step(5.0, "HARMONY legt Stimmen in Akkord-Abständen darüber.", DECK,
         ev=[E(0.3, "page", name="HARMONY"), E(1.0, "ramp", id="harmony", to=0.9, dur=2.0)],
         cur=[K(0.2, "btn:HARMONY", click=True), K(0.9, "knob:harmony", drag=(0, -30))]),
])
chapter("Formant und Pitchmap", [
    step(5.0, "FORMANT verschiebt die Klangfarbe, ohne die Tonhöhe zu ändern.\nVOWEL formt Vokale von A bis U.", DECK,
         ev=[E(0.3, "page", name="FORMANT"), E(1.0, "ramp", id="formant", to=6, dur=1.6), E(2.8, "ramp", id="vowelAmt", to=0.8, dur=1.6)],
         cur=[K(0.2, "btn:FORMANT", click=True), K(0.9, "knob:formant", drag=(0, -25)), K(2.6, "knob:vowelAmt", drag=(0, -25))]),
    step(5.5, "PITCHMAP rastet jede Frequenz auf die Töne einer Tonleiter ein.\nKEY und SCALE wählen die Tonart.", DECK,
         ev=[E(0.3, "page", name="PITCHMAP"), E(1.0, "ramp", id="tuneAmt", to=1.0, dur=1.6), E(2.8, "param", id="tuneScale", v=2)],
         cur=[K(0.2, "btn:PITCHMAP", click=True), K(0.9, "knob:tuneAmt", drag=(0, -25)), K(2.6, "combo:SCALE")]),
])
MEL = [(0.0, [50, 62, 65, 69]), (0.5, [74]), (1.0, [76]), (1.5, [77]), (2.0, [55, 67, 71, 74]), (2.5, [79]), (3.0, [77]), (3.5, [74]),
       (4.0, [53, 65, 69, 72]), (4.5, [72]), (5.0, [71]), (5.5, [69]), (6.0, [50, 62, 65, 69])]
mel_ev = []
for i, (t, ns) in enumerate(MEL): mel_ev += [E(1.2 + t, "off"), E(1.21 + t, "on", n=ns, vel=96)]
chapter("Key Detector", [
    step(8.0, "KEY erkennt die Tonart deiner Melodie: DETECT drücken und spielen.\nDie Anzeige zeigt Grundton, Tonleiter und die Stimmung (A4 in Hz).", DECKKEYS,
         ev=[E(0, "off"), E(0.1, "program", n=3), E(0.3, "page", name="KEY"), E(0.9, "keydetect", on=True)] + mel_ev,
         cur=[K(0.2, "btn:KEY", click=True), K(0.8, "btn:DETECT", click=True), K(1.4, "xy:430,740", click=True)]),
    step(5.0, "SEND TO PITCHMAP übernimmt Tonart, Tonleiter und Stimmung\nin die Pitchmap.", DECK,
         ev=[E(1.2, "sendkey"), E(2.6, "page", name="PITCHMAP"), E(0, "off"), E(0.1, "on", n=[50, 57, 62, 65], vel=84)],
         cur=[K(0.4, "btn:SEND TO PITCHMAP", click=True), K(2.4, "btn:PITCHMAP", click=True)]),
])
chapter("Spectral", [
    step(5.5, "SPECTRAL ist ein Gate im Frequenzbereich: nur Anteile über der Schwelle\nbleiben. FFT SIZE wählt zwischen schnell und fein.", DECK,
         ev=[E(0.3, "page", name="SPECTRAL"), E(1.0, "ramp", id="thresh", to=-30, dur=1.6), E(2.8, "ramp", id="tilt", to=3, dur=1.6)],
         cur=[K(0.2, "btn:SPECTRAL", click=True), K(0.9, "knob:thresh", drag=(0, -25)), K(2.6, "knob:tilt", drag=(0, -25))]),
    step(5.0, "FREEZE hält das Spektrum fest: aus einem Moment wird eine Fläche.", DECK,
         ev=[E(1.0, "param", id="specFreeze", v=1), E(1.4, "off")], cur=[K(0.5, "btn:FREEZE", click=True)]),
])
chapter("Echo, Raum und Tape", [
    step(5.0, "ECHO: ein Bandecho, mit SYNC im Songtempo.", DECK,
         ev=[E(0, "param", id="specFreeze", v=0), E(0.1, "on", n=PAD, vel=84), E(0.3, "page", name="ECHO"), E(1.0, "ramp", id="echoMix", to=0.45, dur=1.4), E(2.6, "param", id="echoSync", v=1)],
         cur=[K(0.2, "btn:ECHO", click=True), K(0.9, "knob:echoMix", drag=(0, -25)), K(2.4, "btn:SYNC", click=True)]),
    step(5.5, "SPACE: Hall, Plate, Room oder Cathedral. DUCK hält den Hall leise,\nsolange du spielst, und lässt ihn in den Pausen aufblühen.", DECK,
         ev=[E(0.3, "page", name="SPACE"), E(1.2, "param", id="spaceType", v=3), E(2.6, "ramp", id="duck", to=0.5, dur=1.5)],
         cur=[K(0.2, "btn:SPACE", click=True), K(1.0, "combo:TYPE"), K(2.4, "knob:duck", drag=(0, -25))]),
    step(5.5, "TAPE bringt Wow, Flutter, Sättigung, Rauschen und Knistern.\nDas VU-Meter zeigt den Pegel.", DECK,
         ev=[E(0.3, "page", name="TAPE"), E(0.3, "param", id="bypTape", v=0), E(1.0, "ramp", id="tapeWow", to=0.5, dur=1.4), E(2.6, "ramp", id="tapeSat", to=0.4, dur=1.4)],
         cur=[K(0.2, "btn:TAPE", click=True), K(0.9, "knob:tapeWow", drag=(0, -25)), K(2.4, "knob:tapeSat", drag=(0, -25))]),
])
chapter("Modulation", [
    step(5.0, "LFO: vier LFOs und eine Zufallsquelle, frei oder im Songtempo.", DECK,
         ev=[E(0.3, "page", name="LFO"), E(1.0, "ramp", id="lfo1Rate", to=0.6, dur=1.5)],
         cur=[K(0.2, "btn:LFO", click=True), K(0.9, "knob:lfo1Rate", drag=(0, -25))]),
    step(6.0, "Zieh die Buchse eines LFOs auf einen beliebigen Regler.\nDer bernsteinfarbene Ring zeigt die Modulation.", FULL,
         ev=[E(2.6, "mod", src=1, id="cutoff", amt=0.45)], cur=[K(0.4, "xy:66,526", click=True), K(2.4, "knob:cutoff", click=True)]),
    step(5.0, "MATRIX zeigt alle 16 Verbindungen mit ihrer Stärke.", DECK,
         ev=[E(0.3, "page", name="MATRIX")], cur=[K(0.2, "btn:MATRIX", click=True), K(1.5, "xy:250,520")]),
    step(5.5, "MACROS: BLOOM, MOTION, DARK und TEXTURE steuern\nmehrere Parameter gleichzeitig.", DECK,
         ev=[E(0.3, "page", name="MACROS"), E(1.0, "ramp", id="macro1", to=0.8, dur=1.6), E(2.8, "ramp", id="macro3", to=0.6, dur=1.6)],
         cur=[K(0.2, "btn:MACROS", click=True), K(0.9, "knob:macro1", drag=(0, -30)), K(2.6, "knob:macro3", drag=(0, -30))]),
])
chapter("MIDI Learn", [
    step(6.0, "Rechtsklick auf einen Regler, MIDI Learn wählen\nund am Controller drehen: fertig.", LEFT,
         ev=[E(1.0, "learn", id="cutoff")] + [E(2.6 + i * 0.12, "learncc", cc=74, v=40 + i * 6) for i in range(12)],
         cur=[K(0.4, "knob:cutoff", click=True)]),
])
chapter("Ansicht anpassen", [
    step(5.0, "Jedes Modul lässt sich mit – einklappen.\nOhne Klaviatur wird das Fenster kompakter.", FULL, ev=[E(1.2, "fold", mask=16)], cur=[K(0.4, "xy:85,656", click=True)]),
    step(5.5, "Klappst du mehr ein, werden die übrigen Regler größer.\nEin Klick auf die Leiste klappt das Modul wieder auf.", FULL,
         ev=[E(1.0, "fold", mask=2 | 8 | 16), E(4.4, "fold", mask=0)], cur=[K(0.4, "xy:543,51", click=True), K(4.0, "xy:480,60", click=True)]),
    step(6.0, "SKIN wechselt das Farbschema: Classic, Night, Ivory, Navy,\nMoss, Oxblood oder Arctic. Daneben die Qualität (Eco, HQ, Ultra).", FULL,
         ev=[E(1.0, "skin", n=3), E(2.6, "skin", n=1), E(4.2, "skin", n=0)], cur=[K(0.4, "xy:900,787", click=True)]),
])
# ---------------------------------------------------------------------------------------------- drONE FX
chapter("drONE FX", [
    step(6.0, "drONE FX ist der Effekt für jede Spur im Mixer:\nGrain, Harmony, Spektral, Echo, Raum und Tape für beliebiges Audio.", FULLFX, inst="fx",
         ev=[E(0, "off"), E(0, "program", n=17, inst="synth"), E(0.2, "program", n=6, inst="fx"), E(0.3, "on", n=[72, 76, 79], vel=96)]),
    step(5.5, "CAPTURE nimmt das Eingangssignal auf. RUN/STOP friert es ein:\nder Effekt klingt weiter, auch wenn die Spur verstummt.", FXDECK, inst="fx",
         ev=[E(0.3, "page", name="CAPTURE", inst="fx"), E(1.6, "param", id="freeze", v=1, inst="fx"), E(2.0, "off")],
         cur=[K(0.2, "btn:CAPTURE", click=True), K(1.2, "btn:RUN/STOP", click=True)]),
    step(5.5, "SPACE mit DUCK SOURCE: der Hall weicht dem Eingang oder\neinem Sidechain-Signal (SC IN) aus, zum Beispiel dem Gesang.", FXDECK, inst="fx",
         ev=[E(0, "param", id="freeze", v=0, inst="fx"), E(0.1, "on", n=[60, 67, 74], vel=90), E(0.3, "page", name="SPACE", inst="fx"),
             E(1.4, "ramp", id="duck", to=0.6, dur=1.4, inst="fx")],
         cur=[K(0.2, "btn:SPACE", click=True), K(1.2, "knob:duck", drag=(0, -25)), K(3.2, "combo:DUCK SOURCE")]),
    step(6.0, "KEY analysiert in drONE FX das Audio selbst und erkennt auch,\nwie weit die Aufnahme von 440 Hz abweicht.", FXDECK, inst="fx",
         ev=[E(0.3, "page", name="KEY", inst="fx"), E(0.8, "keydetect", on=True, inst="fx"), E(0, "off")] + [dict(e, t=e["t"] - 0.2) for e in mel_ev[:16]],
         cur=[K(0.2, "btn:KEY", click=True), K(0.7, "btn:DETECT", click=True)]),
    step(5.0, "Auch drONE FX lässt sich einklappen und umfärben.", FULLFX, inst="fx",
         ev=[E(0, "off"), E(0.1, "on", n=PAD, vel=80), E(1.0, "fold", mask=1, inst="fx"), E(3.6, "fold", mask=0, inst="fx")],
         cur=[K(0.4, "xy:265,58", click=True), K(3.2, "xy:30,200", click=True)]),
])

# ---------------------------------------------------------------------------------------------- timeline
INTRO, CARD, OUTRO = 4.0, 1.6, 5.0
t = INTRO
steps_out, events, views, cards = [], [], [], []
views.append(dict(t0=0, t1=INTRO, inst="synth"))
events += [E(0.0, "program", n=3), E(0.2, "on", n=PAD, vel=84)]
for ci, (title, steps) in enumerate(chapters):
    inst0 = steps[0]["inst"]
    cards.append(dict(t0=t, t1=t + CARD, n=ci + 1, title=title, total=len(chapters)))
    views.append(dict(t0=t, t1=t + CARD, inst=inst0))
    t += CARD
    for st in steps:
        views.append(dict(t0=t, t1=t + st["dur"], inst=st["inst"]))
        for e in st["ev"]:
            e2 = dict(e); e2["t"] = round(t + e["t"], 3); e2.setdefault("inst", st["inst"]); events.append(e2)
        steps_out.append(dict(t0=t, t1=t + st["dur"], chapter=ci + 1, title=title, text=st["text"], cam=st["cam"], inst=st["inst"],
                              cur=[dict(c, t=t + c["t"]) for c in st["cur"]]))
        t += st["dur"]
views.append(dict(t0=t, t1=t + OUTRO, inst="synth"))
events += [E(t, "off"), E(t + 0.05, "on", n=PAD, vel=84), E(t, "page", name="OSC A")]
for e in events:
    e.setdefault("inst", "synth")
    if e["type"] in ("on", "off"): e["inst"] = "synth"   # the instrument always plays; drONE FX processes it
total = t + OUTRO
json.dump(dict(duration=total, events=events, views=views, steps=steps_out, cards=cards, intro=INTRO, outro=OUTRO),
          open(sys.argv[1] if len(sys.argv) > 1 else "/tmp/tut/script.json", "w"), indent=1, ensure_ascii=False)
print("duration %.1f s, %d chapters, %d steps, %d events" % (total, len(chapters), len(steps_out), len(events)))
