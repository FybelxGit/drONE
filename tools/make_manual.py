"""Builds docs/drONE Handbuch.pdf (German) from the screenshots in docs/shots."""
import sys, os
from reportlab.lib.pagesizes import A4
from reportlab.lib.units import mm
from reportlab.lib import colors
from reportlab.lib.styles import ParagraphStyle
from reportlab.platypus import (BaseDocTemplate, PageTemplate, Frame, Paragraph, Spacer, Image,
                                Table, TableStyle, PageBreak, KeepTogether, NextPageTemplate)
from reportlab.pdfbase import pdfmetrics
from reportlab.pdfbase.ttfonts import TTFont
from reportlab.platypus.tableofcontents import TableOfContents

SHOTS = sys.argv[1] if len(sys.argv) > 1 else "docs/shots"
OUT = sys.argv[2] if len(sys.argv) > 2 else "docs/drONE Handbuch.pdf"

F = "/usr/share/fonts/truetype/dejavu/"
pdfmetrics.registerFont(TTFont("Sans", F + "DejaVuSans.ttf"))
pdfmetrics.registerFont(TTFont("SansB", F + "DejaVuSans-Bold.ttf"))
pdfmetrics.registerFont(TTFont("SansI", F + "DejaVuSans-Oblique.ttf"))
pdfmetrics.registerFont(TTFont("Mono", F + "DejaVuSansMono.ttf"))
from reportlab.pdfbase.pdfmetrics import registerFontFamily
registerFontFamily("Sans", normal="Sans", bold="SansB", italic="SansI", boldItalic="SansB")

INK = colors.HexColor("#1e1c18"); RED = colors.HexColor("#a3291f"); MUTED = colors.HexColor("#6b665c")
PAPER = colors.HexColor("#f4efe3")

body = ParagraphStyle("body", fontName="Sans", fontSize=9.6, leading=14, textColor=INK, spaceAfter=5)
small = ParagraphStyle("small", parent=body, fontSize=8.2, leading=11, textColor=MUTED)
cap = ParagraphStyle("cap", parent=small, fontName="SansI", spaceBefore=2, spaceAfter=10)
h1 = ParagraphStyle("h1", fontName="SansB", fontSize=17, leading=22, textColor=INK, spaceBefore=4, spaceAfter=8)
h2 = ParagraphStyle("h2", fontName="SansB", fontSize=11.5, leading=15, textColor=RED, spaceBefore=10, spaceAfter=4)
cell = ParagraphStyle("cell", parent=body, fontSize=8.6, leading=11.5, spaceAfter=0)
cellb = ParagraphStyle("cellb", parent=cell, fontName="SansB")
tip = ParagraphStyle("tip", parent=body, backColor=colors.HexColor("#ebe4d2"), borderPadding=(6, 8, 6, 8),
                     leftIndent=8, rightIndent=8, spaceBefore=6, spaceAfter=10)

W, H = A4
M = 18 * mm
CW = W - 2 * M


class Doc(BaseDocTemplate):
    def afterFlowable(self, f):
        if isinstance(f, Paragraph) and f.style.name in ("h1", "h2"):
            self.notify("TOCEntry", (0 if f.style.name == "h1" else 1, f.getPlainText(), self.page))


def page_deco(c, d):
    c.saveState()
    c.setFillColor(PAPER); c.rect(0, 0, W, H, fill=1, stroke=0)
    c.setFillColor(INK); c.rect(0, H - 9 * mm, W, 9 * mm, fill=1, stroke=0)
    c.setFillColor(colors.HexColor("#e6dfcc")); c.setFont("SansB", 9)
    c.drawString(M, H - 6 * mm, "drONE  /  drONE FX")
    c.setFont("Sans", 8); c.drawRightString(W - M, H - 6 * mm, "Handbuch  Version 1.2")
    c.setFillColor(MUTED); c.setFont("Sans", 8)
    c.drawCentredString(W / 2, 9 * mm, str(d.page))
    c.restoreState()


def cover(c, d):
    c.saveState()
    c.setFillColor(INK); c.rect(0, 0, W, H, fill=1, stroke=0)
    c.setFillColor(colors.HexColor("#e6dfcc"))
    from reportlab.lib.utils import ImageReader
    logo = ImageReader(os.path.join(os.path.dirname(SHOTS), "logo", "drONE_logo_dust_light.png"))
    lw, lh = logo.getSize(); h = 20 * mm
    c.drawImage(logo, M - 2 * mm, H - 72 * mm, h * lw / lh, h, mask="auto")
    c.setFont("Sans", 15); c.drawString(M, H - 82 * mm, "Ambient-Drone-Synthesizer und Texture-Prozessor")
    c.setFont("Sans", 11); c.setFillColor(colors.HexColor("#9d978a"))
    c.drawString(M, H - 92 * mm, "Handbuch für drONE, drONE FX und die Lite-Versionen, Version 1.2  (VST3 / AU / CLAP / Standalone)")
    img = os.path.join(SHOTS, "01_drONE_day.png")
    iw = CW; ih = iw * 798 / 960
    c.drawImage(img, M, 28 * mm, iw, ih)
    c.setFont("Sans", 8); c.drawString(M, 18 * mm, "drONE Audio")
    c.restoreState()


def shot(name, caption, width=CW, crop=None):
    p = os.path.join(SHOTS, name)
    if crop:
        from PIL import Image as PI
        im = PI.open(p).crop(crop)
        p = os.path.join("/tmp", "crop_" + name)
        im.save(p)
    from PIL import Image as PI
    w, h = PI.open(p).size
    return KeepTogether([Image(p, width=width, height=width * h / w), Paragraph(caption, cap)])


def table(rows, widths=(38 * mm, CW - 38 * mm)):
    data = [[Paragraph(a, cellb), Paragraph(b, cell)] for a, b in rows]
    t = Table(data, colWidths=widths)
    t.setStyle(TableStyle([("VALIGN", (0, 0), (-1, -1), "TOP"),
                           ("LINEBELOW", (0, 0), (-1, -1), 0.4, colors.HexColor("#cfc6b0")),
                           ("TOPPADDING", (0, 0), (-1, -1), 3), ("BOTTOMPADDING", (0, 0), (-1, -1), 4)]))
    return t


P = lambda t: Paragraph(t, body)
DECK = (20, 478, 940, 648)   # crop of the lower deck in a synth screenshot
DECK_FX = (20, 478, 940, 648)

s = []
s += [NextPageTemplate("main"), PageBreak()]
s += [Paragraph("Inhalt", h1)]
toc = TableOfContents()
toc.levelStyles = [ParagraphStyle("t1", fontName="SansB", fontSize=10, leading=15, textColor=INK),
                   ParagraphStyle("t2", fontName="Sans", fontSize=9, leading=12.5, leftIndent=12, textColor=MUTED)]
s += [toc, PageBreak()]

# 1 ---------------------------------------------------------------
s += [Paragraph("1  Überblick", h1)]
s += [P("drONE besteht aus zwei Plug-ins mit derselben Klangmaschine. <b>drONE</b> ist ein Instrument: Es wird über MIDI, "
        "die Pianoroll oder die Bildschirmtastatur gespielt und erzeugt seine Töne mit zwei Oszillatoren, Sub, Rauschen "
        "und einem Sample-Oszillator. <b>drONE FX</b> ist ein Effekt für die Mixer-Spur: Er nimmt jedes Eingangssignal auf "
        "und verwandelt es in eine Klangfläche.")]
s += [P("In beiden läuft das Signal durch dieselbe Kette: Granular-Engine, Spektral-Stufe (Formant, "
        "Spectral Gate, Freeze), Tape-Echo, Raum (Hall, Plate, Room, Cathedral), Tape-Stufe, Pitchmap und Ausgang. "
        "Danach folgt ein fester Limiter: Kein Klang verlässt das Plugin lauter als -1 dBFS, egal wie die Regler stehen. "
        "Er schaut 1,5 ms voraus, regelt also weich und ohne Übersteuern. Solange er eingreift, leuchtet unten in der "
        "Info-Leiste die Lampe <b>LIMIT</b>; leuchtet sie dauernd, lohnt es sich, OUTPUT etwas zurückzunehmen.")]
s += [table([
    ("Formate", "VST3 und CLAP (Windows, macOS, Linux), Audio Unit (macOS), Standalone"),
    ("Fenster", "drONE 960 x 798 Pixel, drONE FX 960 x 670 Pixel; frei skalierbar von 70 bis 200 Prozent (Ecke unten rechts ziehen)"),
    ("Presets", "608 Werkspresets drONE (13 Kategorien), 406 Werkspresets drONE FX (11 Kategorien), zusammen über 1000, je 16 Drone-Charaktere in den Lite-Versionen, eigene Presets unbegrenzt"),
    ("Latenz", "abhängig von der FFT-Größe (0,75 x FFT-Größe in Samples), wird dem Host automatisch gemeldet"),
])]
s += [Spacer(1, 6), Paragraph("Installation", h2)]
s += [table([
    ("Windows", "Installer <i>drONE-1.2.0-Windows-Setup.exe</i> ausführen. VST3 landet in C:\\Program Files\\Common Files\\VST3, CLAP in "
                "C:\\Program Files\\Common Files\\CLAP. Ohne Installer: <i>drONE-1.2.0-Windows-Portable.zip</i> entpacken und der beiliegenden Anleitung folgen."),
    ("macOS", "<i>drONE-1.2.0-macOS.pkg</i> öffnen. VST3 nach /Library/Audio/Plug-Ins/VST3, AU nach /Library/Audio/Plug-Ins/Components "
              "(Logic Pro, GarageBand), CLAP nach /Library/Audio/Plug-Ins/CLAP. "
              "Ist das Paket nicht signiert: Rechtsklick auf das Paket und <i>Öffnen</i> wählen."),
    ("Linux", "Archiv entpacken und <i>./install.sh</i> ausführen (nach ~/.vst3 und ~/.clap) oder <i>./install.sh --system</i>."),
])]
s += [P("Danach im Host (FL Studio, Ableton Live, Bitwig, Reaper, Cubase, Logic) einmal nach neuen Plug-ins suchen lassen. "
        "drONE erscheint als Instrument, drONE FX als Effekt.")]
s += [PageBreak()]

# 2 ---------------------------------------------------------------
s += [Paragraph("2  Die Oberfläche", h1)]
s += [shot("01_drONE_day.png", "Abb. 1: drONE in der Tag-Version. Oben die Preset-Leiste, links und rechts die Hauptregler, "
           "in der Mitte das Oszilloskop, darunter das Seiten-Deck und die Klaviatur, ganz unten die Info-Leiste.")]
s += [table([
    ("Preset-Leiste", "Undo/Redo, Preset-Nummer, Name (Klick öffnet den Browser), Vor/Zurück, Speichern, A/B-Vergleich, Würfel und Sperren."),
    ("Hauptregler", "Die zwölf wichtigsten Parameter. Ein bernsteinfarbener Ring zeigt, dass der Regler moduliert wird (Kapitel 4)."),
    ("Oszilloskop", "Kanal 1 (gelb) zeigt das Ausgangssignal, Kanal 2 (blau) das Spectral Gate. Der Regler <b>drONE</b> ist ein Makro "
                    "für den gesamten Charakter. RUN/STOP friert den Klang ein, HOLD macht den Hall unendlich."),
    ("Seiten-Deck", "Zwei Reihen Tasten wählen die Seite. Jede Seite zeigt alle Parameter eines Moduls."),
    ("Klaviatur", "Spielbar mit der Maus, dazu Pitch- und Mod-Rad. Nur im Instrument."),
    ("Info-Leiste", "Erklärt den Regler unter der Maus, zeigt aktive Stimmen, CPU-Last, Qualitätsstufe und den Tag/Nacht-Schalter."),
])]
s += [PageBreak()]
s += [Paragraph("Skins", h2)]
s += [P("Der Schalter <b>SKIN</b> unten rechts öffnet die Farbschemata: Classic, Night, Ivory, Navy, Moss, Oxblood und Arctic. "
        "Die Wahl wird pro Benutzer und getrennt für drONE und drONE FX gespeichert. drONE startet mit Classic, "
        "drONE FX mit dem hellen Ivory-Gehäuse, damit man beide im Projekt sofort auseinanderhält.")]
s += [shot("Skins_drONE.png", "Abb. 2a: Alle Skins von drONE.")]
s += [shot("02_drONE_night.png", "Abb. 2: drONE in der Nachtversion.")]
s += [PageBreak()]
s += [shot("03_drONE_FX_day.png", "Abb. 3: drONE FX hat eine eigene Anordnung: das Oszilloskop links, eine breite Prozessor-Platte mit GRAIN und SPACE rechts, Eingangsbuchsen für Audio und Sidechain.")]
s += [shot("04_drONE_FX_night.png", "Abb. 4: drONE FX in der Nachtversion.")]
s += [PageBreak()]

# 3 ---------------------------------------------------------------
s += [Paragraph("3  Presets, Undo, A/B und Würfel", h1)]
s += [shot("12_topbar.png", "Abb. 5: Die Preset-Leiste.")]
s += [P("Die Leiste von links nach rechts: das <b>drONE-Logo</b> (Klick führt zurück zur Startseite: Library zu, erste Seite "
        "des Decks; der Staub des Logos bewegt sich mit dem Klang), <b>UNDO</b>/<b>REDO</b>, die rote Preset-Nummer, die "
        "<b>Library-Taste</b> (Buchsymbol), der <b>Preset-Name</b>, die Pfeile, die <b>STOP-Taste</b> (Quadrat), <b>SAVE</b>, "
        "<b>A</b>/<b>B</b>/<b>A&gt;B</b>, der <b>Würfel</b> und <b>LOCKS</b>.")]
s += [P("Ein Klick auf den Preset-Namen öffnet ein Auswahlmenü: oben <i>Open library</i>, darunter die Favoriten und je "
        "Kategorie ein Untermenü mit ihren Presets. <b>STOP</b> schneidet alle Stimmen und Ausklänge (Hall, Echo, Tape, "
        "Grains) sofort ab, damit sich der alte und der neue Klang nicht überlagern, wenn man das Preset wechselt. "
        "Das funktioniert auch in den Lite-Versionen (Quadrat rechts neben dem Charakter-Namen).")]
s += [Paragraph("Preset-Library", h2)]
s += [P("Die Library-Taste öffnet die große Ansicht. Links stehen die Kategorien und "
        "<b>Favorites</b>, oben ein Suchfeld und die Tags. Die Tags (Dark, Bright, Moving, Long, Grainy, Smooth, Shimmer, "
        "Tuned, Vocal, Lo-Fi) werden aus den Einstellungen jedes Presets abgeleitet, auch für eigene Presets.")]
s += [table([
    ("Klick", "lädt das Preset, der Browser bleibt offen"),
    ("Doppelklick", "lädt und schließt den Browser"),
    ("Stern (Punkt links)", "markiert als Favorit; gespeichert in Dokumente/drONE/favorites.txt"),
    ("RANDOM", "lädt ein zufälliges Preset aus der aktuellen Auswahl"),
])]
s += [shot("11_preset_browser.png", "Abb. 6: Der Preset-Browser mit Favoriten (Stern) und automatisch vergebenen Tags.", width=CW * 0.92)]
s += [Paragraph("Werkspresets im Überblick", h2)]
s += [P("drONE bringt 104 Werkspresets mit, drONE FX 68. Hier alle nach Kategorie:")]
s += [Paragraph("drONE", h2)]
s += [table([
    ("Pad (14)", "First Light, Glass Choir, Velvet Horizon, Cathedral Halo, Warm Analog Dream, Silk Memory, Amber Fields, Soft Focus, Polar Glass, Dusk Choir, Lydian Bloom, Heatwave, Paper Lanterns, Slow Tide Pad"),
    ("Drone (13)", "Monolith, Deep Field, Iron Sky, Om, Infinite One, Basalt, Hollow Earth, Tanpura Field, Cold Engine, Fifth Pillar, Sunken Bell, Long Shadow, Helium Drone"),
    ("Texture (13)", "Grain Storm, Dust Choir, Tidal Shards, Spectral Rain, Broken Radio, Tuned Haze, Static Garden, Mica Flakes, Insect Choir, Rust Particles, Swarm, Paper Rain, Glitter Fog"),
    ("Keys (10)", "Frozen Bells, Celesta Fog, Music Box Memory, Vowel Organ, Felt Piano Haze, Glass Harp, Tine Dream, Toy Glockenspiel, Kalimba Cloud, Bowed Vibes"),
    ("Bass (8)", "Subterra, Low Orbit, Tectonic, Rubber Sub, Fog Bass, Drone Bass Fifth, Pulse Floor, Night Bass"),
    ("Atmos (10)", "Northern Lights, Ghost Signal, Ocean Memory, Solar Wind, Arctic Station, Desert Night, Rain on Steel, Deep Space Probe, Underwater Cave, Forest at Dawn"),
    ("Lead (5)", "Solo Glass, Saw Comet, Whistle Ghost, Mono Prophet, Vowel Lead"),
    ("Pluck (5)", "Glass Pluck, Raindrop, Harp Shimmer, Dub Stab, Koto Cloud"),
    ("Arp (6)", "Clockwork Stars, Pulse Garden, Rising Steps, Random Fireflies, Minor Sequencer, Tape Arp"),
    ("Cinematic (6)", "Trailer Rise, Suspense Bed, Hope Theme, Dark Corridor, Epic Swell, Lost Signal"),
    ("Lo-Fi (5)", "Cassette Pad, Warped Memory, Vinyl Choir, Dusty Keys, Broken Walkman"),
    ("Vocal (4)", "Aah Choir, Ooh Cloud, Monks, Siren Voices"),
    ("Experimental (5)", "Frequency Shifter, Spectral Smear Pad, Metallic Rain, Whole Tone Dream, Alien Choir")
])]
s += [Paragraph("drONE FX", h2)]
s += [table([
    ("Cloud (9)", "Soft Cloud, Granular Haze, Glass Shards, Ambient Wash, Morning Mist, Particle Bloom, Velvet Grains, Fifth Cloud, Stutter Cloud"),
    ("Space (9)", "Endless Hall, Shimmer Heaven, Small Room, Bright Plate, Stone Cathedral, Twelfth Heaven, Ducked Hall, Modulated Lake, Infinite Pad Maker"),
    ("Freeze (6)", "Deep Freeze, Slow Motion, Glacier, Spectral Ice, Held Breath, Time Smear"),
    ("Character (8)", "Vocal Choir, Octave Down Drone, Fifth Dimension, Tape Memory, Octave Up Halo, Minor Harmonizer, Major Harmonizer, Detuned Chorus Cloud"),
    ("Spectral (9)", "Spectral Breath, Noise Tamer, Pitchmap Choir, Robot Vowels, Frequency Drift, Whisper Gate, Blurred Spectrum, Shift Down, Hirajoshi Map"),
    ("Tape (5)", "Cassette Dream, Old Reel, Vinyl Dust, Seasick, Memory Loss"),
    ("Echo (6)", "Dub Echo, Ping Clouds, Slapback Space, Triplet Drift, Infinite Tape Loop, Shimmer Echo"),
    ("Vocal (4)", "Vocal Air, Frozen Vocal, Vocal Choir Pad, Robot Choir"),
    ("Guitar (4)", "Guitar Swell, Post-Rock Wall, Ebow Drone, Clean Shimmer"),
    ("Drums (4)", "Drum Smear, Snare Clouds, Kick Ghost, Lo-Fi Break"),
    ("Cinematic (4)", "Score Swell, Distant Memory, Tension Rise, Underworld")
])]
s += [Paragraph("Eigene Presets und Presets teilen", h2)]
s += [P("<b>SAVE</b> öffnet ein Menü. <i>Save as user preset</i> fragt nach einem Namen und legt die Datei unter "
        "Dokumente/drONE/Presets/Synth bzw. /FX ab (Endung .drone). Die übrigen Einträge:")]
s += [table([
    ("Export this preset", "schreibt den aktuellen Klang als .drone-Datei an einen beliebigen Ort, z. B. auf den Schreibtisch, um sie zu verschicken"),
    ("Import presets", "übernimmt .drone-Dateien oder einen .zip-Pack in die eigenen Presets (Kategorie USER) und lädt das erste davon"),
    ("Export all user presets as pack", "packt alle eigenen Presets in eine .zip-Datei"),
    ("Show user preset folder", "öffnet den Ordner mit den eigenen Presets"),
], widths=(52 * mm, CW - 52 * mm))]
s += [P(".drone- und .zip-Dateien lassen sich auch einfach auf das Plug-in-Fenster ziehen; im Preset-Browser gibt es dafür die Taste "
        "<b>IMPORT</b>. Jede Datei weiß, ob sie für drONE oder drONE FX gemacht wurde: Presets für das andere Plug-in werden übersprungen. "
        "Ein geladenes Sample wird nicht mitgespeichert, nur die Einstellungen.")]
s += [shot("browser_import.png", "Abb. 7: Preset-Browser mit der Taste IMPORT.", width=CW * 0.8)]
s += [Paragraph("Als WAV exportieren", h2)]
s += [P("<b>SAVE</b> → <i>Render drone to WAV</i> nimmt den aktuellen Klang als Audiodatei auf, ohne die DAW. drONE hält dafür "
        "eine Note oder einen Akkord und schreibt das Ergebnis samt Ausklang als 24-Bit-WAV:")]
s += [table([
    ("Length", "30 Sekunden bis 10 Minuten; die Note wird gehalten und gegen Ende losgelassen, damit der Ausklang mit drauf ist"),
    ("Root note", "Grundton von C1 bis C5"),
    ("Notes", "Einzelnote, Grundton + Quinte, Grundton + Oktave, Moll- oder Dur-Dreiklang oder die gerade auf der Klaviatur gehaltenen Tasten"),
    ("Level", "auf -1 dB normalisiert oder im Originalpegel"),
    ("Sample rate", "48, 44,1 oder 96 kHz"),
], widths=(32 * mm, CW - 32 * mm))]
s += [P("In drONE FX heißt der Eintrag <i>Process audio file to WAV</i>: Man wählt eine Audiodatei, drONE FX schickt sie mit dem "
        "aktuellen Klang durch den Effekt und hängt 10 bis 60 Sekunden Ausklang an. Das Rendern läuft im Hintergrund mit "
        "Fortschrittsanzeige und lässt sich abbrechen; das Plug-in spielt währenddessen normal weiter. Die Dateien landen "
        "vorgeschlagen in Dokumente/drONE/Renders.")]
s += [Paragraph("Undo/Redo und A/B", h2)]
s += [P("Jede Reglerbewegung kommt in den Undo-Verlauf. <b>UNDO</b> und <b>REDO</b> gehen Schritt für Schritt zurück "
        "und vor. <b>A</b> und <b>B</b> sind zwei vollständige Klangspeicher: Man stellt in A einen Klang ein, wechselt zu B, "
        "probiert etwas anderes und vergleicht per Klick. <b>A&gt;B</b> kopiert den aktuellen Speicher in den anderen.")]
s += [Paragraph("Würfel mit Sperren", h2)]
s += [P("Der <b>Würfel</b> erzeugt einen neuen Klang (er rollt dabei kurz) in sinnvollen Grenzen. Jedes Fenster (SOURCE, TEXTURE, "
        "PROCESSOR und jede Seite wie OSC A, OSC B, FILTER, PITCHMAP) hat oben rechts ein <b>Schloss</b>. Ein geschlossenes, rotes "
        "Schloss hält die Einstellungen dieses Fensters fest, wenn gewürfelt wird. Wählt man dagegen ein festes Preset, übernehmen "
        "auch gesperrte Fenster dessen Werte; die Sperre bleibt aber für den nächsten Wurf bestehen. <b>LOCKS</b> zeigt alle Fenster "
        "mit ihrem Sperr-Zustand, hebt alle Sperren auf oder würfelt direkt; die Anzahl steht rechts neben dem Schalter. Die Sperren "
        "werden mit dem Projekt gespeichert, nicht im Preset. Ein Würfelwurf lässt sich mit Undo zurücknehmen.")]
s += [shot("11b_dice_locks.png", "Abb. 8: Das Schloss am Fenster TEXTURE ist zu: Der Würfel lässt Textur (und hier zusätzlich OSC B) unverändert.", width=CW * 0.6)]
s += [Paragraph("Einstellungen zwischen Instanzen übertragen", h2)]
s += [P("Neben dem Schloss sitzt die <b>Kopier-Taste</b>. <i>Copy &lt;Fenster&gt; settings</i> legt die Werte dieses Fensters in die "
        "Zwischenablage, in einer anderen drONE-Instanz im selben Projekt (oder in drONE FX) fügt <i>Paste</i> an derselben Stelle sie ein, "
        "z. B. die Pitchmap mit Tonart, Skala und A4-Referenz für alle Spuren. <i>Copy / Paste the whole sound</i> überträgt alle Einstellungen. "
        "Werte, die das andere Plugin nicht hat, werden übersprungen.")]
s += [PageBreak()]

# 4 ---------------------------------------------------------------
s += [Paragraph("4  Modulation", h1)]
s += [P("drONE hat 16 Modulationsplätze, 4 LFOs, eine Zufallsquelle (Random/Drift), 4 Makros sowie Mod-Rad, "
        "Velocity, Envelope Follower und (in drONE FX) den Sidechain-Eingang als Quellen. Fast jeder Regler kann Ziel sein.")]
s += [Paragraph("Per Drag and Drop verbinden", h2)]
s += [P("Jede Quelle hat eine Buchse mit Aktivitäts-LED. Die Buchse mit der Maus auf einen beliebigen Regler ziehen: "
        "Die Verbindung wird mit +30 Prozent angelegt. Alternativ Rechtsklick auf den Regler und <i>Modulate with</i>. "
        "Der Regler zeigt danach einen bernsteinfarbenen Ring: Das schwache Band ist der Modulationsbereich, "
        "das helle Segment die aktuelle Auslenkung.")]
s += [shot("08_modring_closeup.png", "Abb. 9: Modulationsringe. LFO 1 bewegt Tone, Random die Wellenform, das Makro Bloom Space und Shimmer.", width=CW * 0.45)]
s += [Paragraph("LFO und Random", h2)]
s += [P("Jeder LFO hat sechs Formen (Sine, Triangle, Saw, Square, S&amp;H, Smooth), eine freie Rate in Hz oder, mit "
        "<b>SYNC</b>, einen Notenwert von 4 Takten bis 1/16. Synchronisierte LFOs laufen phasengenau zur Host-Position. "
        "<b>RANDOM</b> liefert langsam driftende Zufallswerte; <b>SMOOTH</b> bestimmt, wie weich die Sprünge sind.")]
s += [shot("05_lfo.png", "Abb. 10: Die Seite LFO.", crop=DECK)]
s += [Paragraph("Matrix", h2)]
s += [P("Die Seite MATRIX zeigt alle 16 Plätze: Quelle, Ziel und Stärke (bipolar, -100 bis +100 Prozent; Doppelklick "
        "setzt auf 0). Mit Drag and Drop angelegte Verbindungen erscheinen hier und lassen sich fein einstellen. "
        "Rechtsklick auf einen Regler und <i>Remove modulation</i> löscht alle Verbindungen zu diesem Ziel.")]
s += [shot("06_matrix.png", "Abb. 11: Die Modulationsmatrix mit den Werksbelegungen der Makros und zwei LFO-Verbindungen.", crop=DECK)]
s += [Paragraph("Makros", h2)]
s += [P("Vier große Regler steuern jeweils mehrere Parameter gleichzeitig. Ab Werk sind sie belegt mit:")]
s += [table([
    ("BLOOM", "Space Mix, Raum-Decay, Shimmer: der Klang öffnet sich und wird größer"),
    ("MOTION", "Spectral Motion, Drift, Raum-Modulation: mehr Bewegung"),
    ("DARK", "Tiefpass, Dämpfung, Spektral-Tilt: dunkler und weicher"),
    ("TEXTURE", "Grain-Größe, Positions-Streuung, Pitch-Jitter: körniger"),
])]
s += [P("Die Belegung ist frei änderbar (Matrix oder Drag and Drop von der OUT-Buchse). Die Seite zeigt neben jedem "
        "Makro, wohin es gerade wirkt. Makros lassen sich wie jeder Parameter im Host automatisieren.")]
s += [shot("07_macros.png", "Abb. 12: Die Seite MACROS mit weiteren Quellen (Mod-Rad, Velocity, Envelope Follower).", crop=DECK)]
s += [Paragraph("MIDI Learn", h2)]
s += [P("Rechtsklick auf einen Regler und <b>MIDI Learn</b> wählen, dann einen Regler am MIDI-Controller bewegen. "
        "Während des Lernens blinkt das Namensschild. Zugewiesene Regler tragen ein kleines <b>M</b>; "
        "<i>Clear MIDI</i> löst die Zuordnung. Die Zuordnungen werden mit dem Projekt gespeichert.")]
s += [shot("09_knob_menu.png", "Abb. 13: Das Kontextmenü eines Reglers.", width=CW * 0.55)]
s += [shot("10_midi_learn.png", "Abb. 14: TONE wartet auf einen MIDI-Controller.", width=CW * 0.5)]
s += [PageBreak()]

# 5 ---------------------------------------------------------------
s += [Paragraph("5  Klangquellen", h1)]
s += [Paragraph("Oszillatoren, Filter und Hüllkurven (drONE)", h2)]
s += [P("Die Seiten OSC A, OSC B und SUB/NOISE erzeugen den Grundklang: zwei stufenlos überblendbare Wellenformen "
        "mit Unison und Detune, Sub-Oszillator und farbiges Rauschen. FILTER, AMP ENV und FILT ENV formen ihn. "
        "Die Hüllkurven lassen sich grafisch an den Punkten oder mit Reglern einstellen; CURVE bestimmt, ob die "
        "Segmente linear oder exponentiell verlaufen.")]
s += [Paragraph("Sample-Import", h2)]
s += [P("Eine Audiodatei (WAV, AIFF, FLAC, MP3, OGG) einfach auf das Plug-in-Fenster ziehen oder auf der Seite SAMPLE "
        "<b>LOAD</b> drücken. Im Instrument wird die Datei zum dritten Oszillator: <b>LEVEL</b>, <b>START</b> (weiße Linie), "
        "<b>ROOT</b> (welche Taste die Originaltonhöhe spielt) und <b>LOOP</b>. Feldaufnahmen, Stimmen oder Gitarrenakkorde "
        "werden so direkt in die Granular-Engine geschickt. <b>CLEAR</b> entfernt das Sample. Der Dateipfad wird mit dem "
        "Projekt gespeichert.")]
s += [shot("13_sample.png", "Abb. 15: Die Seite SAMPLE mit geladener Feldaufnahme.", crop=DECK)]
s += [P("In drONE FX landet eine geladene Datei im Capture-Speicher und wird sofort eingefroren. So arbeitet der Effekt "
        "auch ohne Eingangssignal. Der weiße Strich zeigt die Leseposition (HEAD).")]
s += [shot("14_fx_capture.png", "Abb. 16: drONE FX, Seite CAPTURE mit geladener Datei.", crop=DECK_FX)]
s += [Paragraph("Stimmen, Glide, Akkorde und Arpeggiator", h2)]
s += [table([
    ("VOICE MODE", "Poly (8 Stimmen), Mono oder Legato. Bei Legato wird die Hüllkurve beim Überbinden nicht neu gestartet."),
    ("GLIDE", "Gleitzeit zwischen Tönen im Mono- und Legato-Betrieb (0 bis 2 s)."),
    ("CHORD", "Ein Tastendruck spielt einen ganzen Akkord: Octave, Fifth, Major, Minor, Sus2, Sus4, Maj7, Min7, Add9, Min9."),
    ("ARP", "Arpeggiator mit Up, Down, Up/Down, Random, As Played; Rate 1/1 bis 1/32 inklusive Triolen, 1 bis 3 Oktaven, "
            "GATE für die Notenlänge, LATCH hält die Noten nach dem Loslassen. Läuft synchron zum Host-Tempo."),
])]
s += [shot("20_arp_voice.png", "Abb. 17: Die Seite ARP/VOICE.", crop=DECK)]
s += [PageBreak()]

# 6 ---------------------------------------------------------------
s += [Paragraph("6  Textur und Spektral", h1)]
s += [P("<b>GRAIN</b> zerlegt das Signal in kurze Körner (Size, Density, Stretch, Position, Scatter, Spread, Drift). "
        "<b>HARMONY</b> legt Stimmen in Akkordstrukturen darüber, mit optionalem Skalen-Lock.")]
s += [Paragraph("Formant und Pitchmap", h2)]
s += [P("<b>FORMANT</b> verschiebt die Klangfarbe unabhängig von der Tonhöhe, mit Breite und fünf Vokalfiltern. "
        "<b>PITCHMAP</b> zieht jede Frequenz auf die nächste Note der gewählten Tonart (18 Skalen) und kann dabei die "
        "Formanten behalten. FREQ SHIFT verschiebt linear in Hz, WARP staucht oder dehnt das Spektrum. Die Pitchmap ist die letzte "
        "Stufe vor dem Ausgang, nach Echo, Raum und Tape: Wow, Flutter und Raum-Modulation verstimmen den Klang danach nicht mehr, "
        "die eingestellte Tonart kommt also genau so heraus. Solange sie aktiv ist, meldet das Plugin dem Host etwa 30 ms mehr Latenz.")]
s += [shot("23_fx_pitchmap_night.png", "Abb. 18: Pitchmap in drONE FX (Nachtversion). Die Lampen zeigen die aktiven Töne der Skala; ein Klick schaltet die Grundtonart.", crop=DECK_FX)]
s += [Paragraph("Key Detector", h2)]
s += [P("Die Seite <b>KEY</b> erkennt wie Auto-Key die Tonart einer Melodie. <b>DETECT</b> einschalten und die Melodie oder Akkorde "
        "spielen: Beide Plugins analysieren ihren <i>Ausgang</i>, also das, was tatsächlich klingt, mit Verstimmung, Oktaven und Pitch-Effekten. Ein Preset, dessen Oszillator eine Quinte höher steht, wird deshalb in der Tonart erkannt, die man hört, nicht in der der gedrückten Taste. Nach wenigen "
        "Sekunden zeigt die Anzeige Grundton, Tonleiter (Dur, Moll, Dorisch, Mixolydisch, Lydisch, Phrygisch, Harmonisch Moll), "
        "die Stimmung als A4 in Hz und die Abweichung von 440 Hz in Cent. Die Balken zeigen, wie oft jeder Ton vorkommt; "
        "die Töne der erkannten Tonleiter leuchten hell. <b>SEND TO PITCHMAP</b> übernimmt Grundton, Tonleiter und A4-Referenz "
        "in die Pitchmap, <b>RESET</b> beginnt neu. Die Analyse folgt Tonartwechseln mit etwa 20 Sekunden Gedächtnis.")]
s += [shot("24_key_detector.png", "Abb. 18a: Key Detector in drONE FX: A-Moll, gestimmt auf A4 = 435,5 Hz (-17,7 Cent).", crop=DECK_FX)]
s += [shot("25_key_sent_pitchmap.png", "Abb. 18b: Nach SEND TO PITCHMAP: Pitchmap steht auf A-Moll, der Regler A4 REF auf der erkannten Stimmung.", crop=DECK_FX)]
s += [shot("30_synth_key_detector.png", "Abb. 18c: Key Detector im Instrument: eine Melodie in D-Dorisch wird erkannt.", crop=DECK)]
s += [Paragraph("Spectral Gate und Spectral Freeze", h2)]
s += [P("Das Spectral Gate lässt nur Frequenzanteile über der Schwelle durch (Threshold, Depth, Tilt, Motion, Tame, "
        "Release, Blur). <b>FFT SIZE</b> wählt zwischen 512 und 4096 Punkten: klein für schnelle Reaktion, groß für feine "
        "Auflösung. <b>FREEZE</b> hält das aktuelle Spektrum fest und lässt es endlos weiterklingen, während die Phasen "
        "sanft weiterlaufen. So entsteht aus einem einzelnen Moment eine stehende Fläche.")]
s += [shot("19_spectral_freeze.png", "Abb. 19: Die Seite SPECTRAL mit aktivem FREEZE.", crop=DECK)]
s += [PageBreak()]

# 7 ---------------------------------------------------------------
s += [Paragraph("7  Echo, Raum und Tape", h1)]
s += [Paragraph("Tape-Echo", h2)]
s += [P("Ein Bandecho mit TIME (frei) oder, mit <b>SYNC</b>, einem Notenwert (DIVISION). FEEDBACK, TONE und WOW bestimmen, "
        "wie die Wiederholungen dunkler werden und leicht schwanken. MIX regelt den Anteil.")]
s += [shot("16_echo.png", "Abb. 20: Die Seite ECHO.", crop=DECK)]
s += [Paragraph("Raumtypen und Ducking", h2)]
s += [P("<b>TYPE</b> wählt zwischen Hall, Plate (dicht und hell), Room (klein) und Cathedral (sehr groß). "
        "<b>DUCK</b> senkt den Hall ab, solange Signal anliegt, und lässt ihn in den Pausen aufblühen: "
        "Der Klang bleibt klar und die Fläche wächst zwischen den Tönen.")]
s += [shot("17_space.png", "Abb. 21: Die Seite SPACE im Instrument (Plate, Ducking aktiv).", crop=DECK)]
s += [Paragraph("Sidechain in drONE FX", h2)]
s += [P("drONE FX hat einen zusätzlichen Sidechain-Eingang. Unter <b>DUCK SOURCE</b> wählt man, ob das Ducking auf das "
        "eigene Eingangssignal oder auf den Sidechain reagiert. Beispiel: drONE FX auf der Pad-Spur, Kick oder Gesang "
        "im Host auf den Sidechain routen, DUCK SOURCE auf <i>Sidechain</i>: Die Fläche weicht dem Gesang aus. "
        "Der Sidechain steht außerdem als Modulationsquelle zur Verfügung, etwa für das Spectral Gate.")]
s += [shot("18_fx_space_duck.png", "Abb. 22: drONE FX, Seite SPACE mit DUCK SOURCE = Sidechain.", crop=DECK_FX)]
s += [Paragraph("Tape / Lo-Fi", h2)]
s += [table([
    ("WOW / FLUTTER", "langsame und schnelle Tonhöhenschwankung wie bei einer alten Bandmaschine"),
    ("SATURATE", "Bandsättigung, überabgetastet berechnet (siehe Qualität)"),
    ("HISS / CRACKLE", "Bandrauschen und Vinyl-Knistern"),
    ("AGE", "Höhenverlust und Unschärfe eines abgenutzten Bandes"),
])]
s += [P("Das VU-Meter zeigt den Ausgangspegel mit echter VU-Skala und Zeigerträgheit; 0 VU entspricht -12 dBFS RMS.")]
s += [shot("15_tape.png", "Abb. 23: Die Seite TAPE mit VU-Meter.", crop=DECK)]
s += [PageBreak()]

# 7b ---------------------------------------------------------------
s += [Paragraph("8  drONE Lite und drONE FX Lite", h1)]
s += [P("Beide Plugins gibt es zusätzlich als Lite-Version mit nur einem Regler: <b>drONE</b>. Er fährt den Klang vom rohen Signal "
        "(RAW, links) zur fertigen Drone-Atmosphäre (DRONE, rechts). Im Hintergrund läuft dieselbe Klangmaschine wie in den großen Plugins; "
        "der Regler blendet viele Parameter gleichzeitig über (Grain-Wolke, Raum, Shimmer, Harmonie, Tape, Echo, Hüllkurve, Filter, Bewegung).")]
s += [table([
    ("drONE Lite", "Instrument. Ganz links ein trockener, direkt spielbarer Synth-Ton; ganz rechts eine schwebende Fläche mit langem Raum und Tape-Bewegung."),
    ("drONE FX Lite", "Effekt. Ganz links fast trocken mit kurzem Raum; ganz rechts eine endlose, gestreckte Wolke aus dem Eingangssignal."),
    ("Logo", "Das drONE-Logo zerfällt von links nach rechts zu Staub. Je weiter der Regler aufgedreht ist und je lauter der Klang, desto mehr löst es sich auf und desto schneller treibt der Staub."),
    ("Stop", "Die Taste mit dem Quadrat neben dem Namen schneidet den Ausklang sofort ab."),
])]
s += [shot("lite_synth_85.png", "Abb. 23a: drONE Lite, Regler bei 85 %.", width=CW * 0.62)]
s += [shot("lite_fx_15.png", "Abb. 23b: drONE FX Lite, Regler bei 15 %.", width=CW * 0.62)]
s += [P("Über dem Regler wählt man mit den Pfeilen oder per Klick auf den Namen einen von 16 <b>Drone-Charakteren</b>, z. B. Cathedral, Monolith, Monks oder Underwater "
        "im Instrument und Endless Hall, Deep Freeze, Dub Echo oder Glacier im Effekt. Der Charakter bestimmt, in welche Atmosphäre der Regler den Klang verwandelt. "
        "Die Charaktere erscheinen auch in der Programmliste des Hosts.")]
s += [P("Die Lite-Versionen speichern nur die Reglerstellung und den Charakter. Projekte lassen sich nicht zwischen Lite und Vollversion austauschen.")]
s += [PageBreak()]

# 8 ---------------------------------------------------------------
s += [Paragraph("9  Qualität, CPU und Hilfe", h1)]
s += [P("In der Info-Leiste wählt man die Qualitätsstufe:")]
s += [table([
    ("Eco", "FFT höchstens 1024, maximal 64 Grains, Unison höchstens 3, Tape ohne Oversampling. Für große Projekte oder schwache Rechner."),
    ("HQ", "Standard. Volle FFT-Auswahl, Tape-Stufe mit 2-fachem Oversampling."),
    ("Ultra", "Wie HQ, Tape-Stufe mit 4-fachem Oversampling. Für den finalen Mixdown."),
])]
s += [P("Daneben stehen die CPU-Last des Plug-ins und im Instrument die Anzeige der aktiven Stimmen. "
        "Fährt man mit der Maus über einen Regler, erklärt die Info-Leiste links, was er tut.")]
s += [shot("21_infobar.png", "Abb. 24: Info-Leiste mit Erklärung, Stimmen-LEDs, CPU, Qualitätsstufe und Tag/Nacht-Schalter.")]
s += [Paragraph("Bedienung in Kürze", h2)]
s += [table([
    ("Regler ziehen", "auf und ab oder seitlich ziehen; Doppelklick setzt auf den Standardwert"),
    ("Rechtsklick", "MIDI Learn, Clear MIDI, Modulate with, Remove modulation, Reset to default"),
    ("Buchse ziehen", "Modulationsquelle auf Regler ziehen"),
    ("Datei ziehen", "Audiodatei auf das Fenster ziehen lädt sie als Sample bzw. Capture; .drone- und .zip-Dateien werden als Presets importiert"),
    ("Fenstergröße", "Ecke unten rechts ziehen; das Seitenverhältnis bleibt erhalten"),
])]
s += [Paragraph("Tipps", h2)]
s += [Paragraph("Schneller Einstieg: ein Preset aus <i>Drone</i> laden, einen Akkord halten und nur die vier Makros "
                "bewegen. Danach mit DICE und gesperrter Quelle neue Texturen für denselben Grundklang suchen.", tip)]
s += [Paragraph("Für lange Flächen ohne Matsch: DUCK auf 30 bis 50 Prozent, DARK leicht aufdrehen und auf der Seite "
                "TAPE etwas WOW hinzufügen. Das Ohr empfindet die kleinen Schwankungen als lebendig.", tip)]

frame_main = Frame(M, 16 * mm, CW, H - 16 * mm - 14 * mm, id="f")
frame_cover = Frame(M, M, CW, H - 2 * M, id="c")
doc = Doc(OUT, pagesize=A4, title="drONE Handbuch", author="drONE Audio",
          pageTemplates=[PageTemplate("cover", [frame_cover], onPage=cover),
                         PageTemplate("main", [frame_main], onPage=page_deco)])
doc.multiBuild(s)
print("wrote", OUT)
