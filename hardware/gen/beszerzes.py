"""Beszerzési lista egy készlethez (vezérlő + LED- + relé- + bemeneti modul): bom/*.csv → bom/beszerzes.csv

D85: soronként a legolcsóbb forrás (a házak később, programozó kézben) – Hestore (nettó ár + 27 % ÁFA; 25 000 Ft bruttó alatt + szállítás) vagy LCSC (a JLC-s
NYÁK-rendeléshez csapva, közös szállítással; USD × árfolyam + 27 % ÁFA). A Hestore-árat és -készletet a termékoldalról,
az LCSC-t a JLC alkatrészkeresőjéből kéri le (gen/lcsc.py; gyorsítótár: out/hestore/, out/lcsc/). Ha a BOM-ban olyan tétel
van, amihez a FORRAS táblában nincs sor (és nem ellenállás / kondenzátor), „HIBA” – így új alkatrész nem maradhat ki.

Használat (a hardware/ mappából):
    python3 gen/beszerzes.py             # a gyorsítótárból (ami nincs benne, azt letölti)
    python3 gen/beszerzes.py --frissit   # minden árat újra lekér (rendelés előtt: ár, készlet)
"""
import csv, html, math, os, re, sys, time, urllib.request
G = os.path.dirname(os.path.abspath(__file__))
H = os.path.dirname(G)
sys.path.insert(0, G)
import lcsc

LAPOK = ['vezerlo', 'led-modul', 'rele-modul', 'bemeneti-modul']
CACHE = os.path.join(H, 'out', 'hestore')
AFA = 1.27
USD_HUF = 360            # becslés – rendelés előtt a JLC/LCSC pénztárában ellenőrizni
HESTORE_INGYENES = 25000  # Ft bruttó felett ingyenes a GLS CsomagPont
HESTORE_SZALLITAS = 1257  # Ft bruttó alatta

# 2026-11-09 (D107): az árak a JLC alkatrészkeresőjéből jönnek – ez a JLC beültetési raktára, nem az LCSC kínálata. A kosár
# LCSC-be töltésekor 11 kód nem létezett, 14 pedig 0 készleten volt (utánrendelés → az egész csomag várna). Ezek helyett
# azonos értékű / tokú / tűrésű, az LCSC-n készleten lévő típus (UNI-ROYAL 0603WAF…, FH, Samsung, Worldsemi):
LCSC_CSERE = {
    'C177652': ('C22775', '0603WAF1000T5E'), 'C177608': ('C25803', '0603WAF1003T5E'), 'C177661': ('C22859', '0603WAF100JT5E'),
    'C22356561': ('C22865', '0603WAF1242T5E'), 'C5140933': ('C17437', '0805W8F1200T5E'), 'C177649': ('C21190', '0603WAF1001T5E'),
    'C22356472': ('C22908', '0603WAF2491T5E'), 'C3152145': ('C23185', '0603WAF499JT5E'), 'C177609': ('C23162', '0603WAF4701T5E'),
    'C177641': ('C23186', '0603WAF5101T5E'), 'C5140721': ('C23206', '0603WAF5602T5E'),
    'C482468': ('C1642', '0603CG120J500NT'), 'C328337': ('C22807', '0603WAF1503T5E'), 'C100784': ('C22842', '0603WAF1541T5E'),
    'C146681': ('C116352', 'CL21B105KAFNNNE'), 'C103415': ('C4190', '0603WAF2201T5E'), 'C3016249': ('C8218', '0603WAF2000T5E'),
    'C103416': ('C31850', '0603WAF2202T5E'), 'C465158': ('C91701', '0603CG220J500NT'), 'C168293': ('C22912', '0603WAF2372T5E'),
    'C328355': ('C23138', '0603WAF3300T5E'), 'C103658': ('C23178', '0603WAF4703T5E'), 'C168328': ('C23065', '0603WAF4990T5E'),
    'C170667': ('C23238', '0603WAF7150T5E'), 'C2874885': ('C114586', 'WS2812B-B/W'),
    # 2026-11-10: a C1713 (CL21A106KOQNNNE, 16 V) a rendelés előtt 0 készletre fogyott → ugyanaz a sorozat 25 V-on
    'C1713': ('C15850', 'CL21A106KAYNNNE'),
    # 2026-11-11: a C103657 (RTT034702FTP, 47k) az újrarendeléskor 0 készleten → UNI-ROYAL
    'C103657': ('C25819', '0603WAF4702T5E'),
}
# 2026-11-10: a TI-mintaprogram kérelmét (CS3639538) a TI megjegyzés nélkül lezárta → a TI-tételek is az LCSC-ről
# (érték → LCSC-kód, darab, típus, USD-egységár 11-10). Az ESD2CAN24 helyett a Nexperia PESD2CAN24T-Q (SOT-23, azonos lábkiosztás), a ULN2803ADWR
# helyett a HANSCHIP ULN2803ADWMRG (SOP-18 300 mil), az LMR36015BRNXR helyett ugyanaz kis tekercsben (BRNXT – az R-es 0 készleten);
# 2026-11-11 (D113): helyette az FBRNXR – ugyanaz a chip, 1 MHz, állítható, RNX tok, csak FPWM ($2,94 a $5,52 helyett).
# 2026-11-10 (Balázs): tartalék a nehezen beforrasztható (finom osztású / alul forrasztott) tokokból, máshol 5–10 % –
# a passzívokból és a többi IC-ből már eddig is volt; ezek a végleges darabszámok (az LCSC 5-ös lépcsőit figyelembe véve)
VESZ_FELULIR = {'C32843': 2, 'C2155674': 3, 'C3235556': 3, 'C165948': 5, 'C3031779': 5,   # W5500, TPS2595, LM66200, USB-C, 8 MHz
                'C15850': 20}   # 10 µF 0805: az LCSC minimuma 20 db
TI_LCSC = {
    'TCAN1044AVDRQ1': ('C3234993', 2, 'TCAN1044AVDRQ1', 0.4355), 'UCC27524DR': ('C465729', 4, 'UCC27524DR', 0.3722),
    'INA181A2IDBVR': ('C2058784', 5, 'INA181A2IDBVR', 0.3702), 'ESD2CAN24-Q1': ('C28933048', 5, 'PESD2CAN24T-QR (Nexperia)', 0.1028),
    'TPD4E05U06DQAR': ('C138714', 5, 'TPD4E05U06DQAR', 0.0842), 'HDC3020DEFR': ('C7472806', 2, 'HDC3020DEFR', 2.5481),
    'ULN2803ADWR': ('C2977078', 5, 'ULN2803ADWMRG (HANSCHIP)', 0.2002), 'LMR36015BRNXR': ('C1850339', 2, 'LMR36015FBRNXR (FPWM)', 2.9446),
}

# (érték, footprint) → forrás.  Érték None = a footprint minden értékére (csatlakozók, ahol az érték a funkció neve).
# h = Hestore termékazonosító (prod_<h>.html); l = LCSC-keresés: {'q': kulcsszó, 'tok': tok-részlet, 'tipus': típus-részlet}
# vagy {'R': (érték, tok)} / {'C': (érték, tok, min. V, dielektrikumok)} – ellenállásnál és kondenzátornál a BOM-ból magától;
# ti = a TI-rendelésből jön (az LCSC-ár csak tájékoztató), k = kézben; vesz = darabszám; n = megjegyzés; g = csoportnév.
TUSKE = {'q': 'PZ254V-11-40P', 'tipus': 'PZ254V-11-40P'}
FORRAS = {
    # --- kondenzátorok (a többi 0603/0805/1206/1210-es ellenállás és kondenzátor magától: LCSC + a lenti Hestore-kód)
    ('47µ/50V', 'CP_Elec_6.3x7.7'): dict(l={'q': '47uF 50V SMD electrolytic', 'tok': 'd6.3xl7.7'}),
    ('470µ/50V', 'CP_Radial_D10.0mm_P5.00mm'): dict(l={'q': 'ERG50V470M10X20', 'tipus': 'ERG50V470M10X20'},
                                                    n='D99: low-ESR, 1,56 A @ 100 kHz (nem polimer – az ESR csillapít); Ø10 × 20 mm'),
    ('100n', 'C_0603_1608Metric'): dict(h='10024356'),
    ('10n', 'C_0603_1608Metric'): dict(h='10027791'),
    ('1n', 'C_0603_1608Metric'): dict(h='10027792'),
    ('1µ', 'C_0603_1608Metric'): dict(h='10036059', g='1u0603'),
    ('1µ/16V', 'C_0603_1608Metric'): dict(h='10036059', g='1u0603'),
    ('22p', 'C_0603_1608Metric'): dict(h='10027787'),
    ('22n', 'C_0603_1608Metric'): dict(h='10027796'),
    ('4µ7', 'C_0603_1608Metric'): dict(h='10037167', l={'C': ('4µ7', '0603', 6.3, ('X5R', 'X7R'))}),
    ('6,8n', 'C_0603_1608Metric'): dict(h='10049421'),
    ('10µ', 'C_0805_2012Metric'): dict(h='10034452', g='10u0805'),
    ('10µ/10V', 'C_0805_2012Metric'): dict(h='10034452', g='10u0805'),
    ('10µ/16V', 'C_0805_2012Metric'): dict(h='10034452', g='10u0805'),
    ('1µ/25V', 'C_0805_2012Metric'): dict(h='10027753'),
    ('1µ/50V', 'C_0805_2012Metric'): dict(h='10033068'),
    ('22µ', 'C_0805_2012Metric'): dict(h='10049425', l={'C': ('22µ', '0805', 6.3, ('X5R', 'X7R'))}),
    ('4µ7', 'C_0805_2012Metric'): dict(h='10042711'),
    ('22µ', 'C_1206_3216Metric'): dict(g='22u1206', l={'C': ('22µ', '1206', 10, ('X5R', 'X7R'))}),
    ('22µ/10V', 'C_1206_3216Metric'): dict(g='22u1206', l={'C': ('22µ', '1206', 10, ('X5R', 'X7R'))}),
    ('10µ/50V', 'C_1210_3225Metric'): dict(h='10038374'),
    # --- kvarcok
    ('25MHz ±30ppm', 'Crystal_SMD_3225-4Pin_3.2x2.5mm'): dict(l={'q': 'SX3B25.000F1010F30', 'tipus': 'SX3B25'},
                                                              n='CL = 10 pF, ESR ≤ 30 Ω (W5500) → C40/C41 = 12 pF'),
    ('8MHz', 'Crystal_SMD_3225-4Pin_3.2x2.5mm'): dict(h='10043000', l={'q': '3TJ480000JWLAC', 'tipus': '3TJ480000JWLAC'},
                                                      n='CL = 10 pF, ESR ≤ 120 Ω (STM32L4 HSE: gm-tartalék ~7) → a rajz szerinti 12 pF'),
    # --- diódák
    ('SS16', 'D_SMA'): dict(h='10038974', l={'q': 'SS16 DO-214AC', 'tok': 'DO-214AC', 'tipus': 'SS16'}),
    ('SS56B', 'D_SMB'): dict(l={'q': 'SS56B', 'tok': 'SMB', 'tipus': 'SS56B'}),
    ('SMBJ28A', 'D_SMB'): dict(l={'q': 'SMBJ28A', 'tok': 'SMB', 'tipus': 'SMBJ28A'}),
    ('SMBJ6.0A', 'D_SMB'): dict(l={'q': 'SMBJ6.0A', 'tok': 'SMB', 'tipus': 'SMBJ6.0A'}),
    ('SS56C', 'D_SMC'): dict(h='10043211', l={'q': 'SS56C', 'tok': 'SMC', 'tipus': 'SS56C'}),
    ('BZT52C15', 'D_SOD-123'): dict(h='10039913', l={'q': 'BZT52C15', 'tok': 'SOD-123', 'tipus': 'BZT52C15'}),
    ('SMF5.0A', 'D_SOD-123F'): dict(h='10048902', l={'q': 'SMF5.0A', 'tok': 'SOD-123F', 'tipus': 'SMF5.0A'}),
    ('BAT54HT1G', 'D_SOD-323'): dict(h='10034567', l={'q': 'BAT54WS', 'tok': 'SOD-323', 'tipus': 'BAT54'}),
    # --- IC-k
    ('ESP32-C6-WROOM-1-N8', 'ESP32-C6-WROOM-1'): dict(h='10049443', l={'q': 'ESP32-C6-WROOM-1-N8', 'tipus': 'ESP32-C6-WROOM-1-N8'},
                                                      vesz=1, n='8 MB flash – a firmware 4 MB-ra van beállítva'),
    ('W5500', 'LQFP-48_7x7mm_P0.5mm'): dict(h='10035622', l={'q': 'W5500', 'tok': 'LQFP', 'tipus': 'W5500'}, vesz=1),
    ('AP2112K-3.3TRG1', 'SOT-23-5'): dict(h='10047483', l={'q': 'AP2112K-3.3TRG1', 'tipus': 'AP2112K-3.3'}),
    ('USBLC6-2SC6', 'SOT-23-6'): dict(h='10034399', l={'q': 'USBLC6-2SC6', 'tok': 'SOT-23-6', 'tipus': 'USBLC6-2SC6'}),
    ('LM66200DRLR', 'SOT-583-8'): dict(h='10051566', l={'q': 'LM66200DRLR', 'tipus': 'LM66200'}),
    ('LMR33630ADDA', 'Texas_HSOP-8-1EP_3.9x4.9mm_P1.27mm_ThermalVias'): dict(l={'q': 'LMR33630ADDAR', 'tipus': 'LMR33630ADDA'}),
    ('TPS259531DSGR', 'Texas_DSG0008A_WSON-8-1EP_2x2mm_P0.5mm_EP0.9x1.6mm'): dict(l={'q': 'TPS259531DSGR', 'tipus': 'TPS259531'}),
    ('MC78L12ACDR2G', 'SOIC-8_3.9x4.9mm_P1.27mm'): dict(l={'q': 'MC78L12ACDR2G', 'tok': 'SO', 'tipus': '78L12'}),
    ('NCE6080K', 'TO-252-2'): dict(l={'q': 'NCE6080K', 'tok': 'TO-252', 'tipus': 'NCE6080K'}, vesz=7, n='D85 – az NTD5C648NL megszűnt'),
    ('NCEP6090AGU', 'ONSemi_SO-8FL_488AA'): dict(l={'q': 'NCEP6090AGU', 'tok': 'DFN', 'tipus': 'NCEP6090AGU'}, vesz=2,
                                                n='D85 – az NTMFS5C604NL nem kapható; power-SO8 (5 × 6), az SO-8FL padképére'),
    ('TCAN1044AVDRQ1', 'SOIC-8_3.9x4.9mm_P1.27mm'): dict(ti=1, l={'q': 'TCAN1044AVDRQ1', 'tipus': 'TCAN1044'}),
    ('LMR36015BRNXR', 'TI_VQFN-HR-12_RNX0012B'): dict(ti=1, l={'q': 'LMR36015BRNXR', 'tipus': 'LMR36015B'}),
    ('UCC27524DR', 'SOIC-8_3.9x4.9mm_P1.27mm'): dict(ti=1, l={'q': 'UCC27524DR', 'tipus': 'UCC27524'}),
    ('INA181A2IDBVR', 'SOT-23-6'): dict(ti=1, l={'q': 'INA181A2IDBVR', 'tipus': 'INA181A2'}),
    ('ESD2CAN24-Q1', 'SOT-23'): dict(ti=1, l={'q': 'ESD2CAN24QDBZRQ1', 'tipus': 'ESD2CAN24'}),
    ('TPD4E05U06DQAR', 'USON-10_2.5x1.0mm_P0.5mm'): dict(ti=1, l={'q': 'TPD4E05U06DQAR', 'tipus': 'TPD4E05U06'}),
    ('ULN2803ADWR', 'SOIC-18W_7.5x11.6mm_P1.27mm'): dict(ti=1, l={'q': 'ULN2803ADWR', 'tipus': 'ULN2803'}),
    ('HDC3020DEFR', 'TI_WSON-8-1EP_2.5x2.5mm_DEF0008A'): dict(ti=1, l={'q': 'HDC3020DEFR', 'tipus': 'HDC3020'}),
    ('STM32L433RCT3', 'LQFP-64_10x10mm_P0.5mm'): dict(k=1),
    ('SN65HVD230D', 'SOIC-8_3.9x4.9mm_P1.27mm'): dict(k=1),
    # D94: izolált CAN mindhárom modulon (a LED-modulon leválaszt), izolált 5 V-os DC-DC a LED-modulon
    ('CA-IS3052G', 'SOIC-8_7.5x5.85mm_P1.27mm'): dict(l={'q': 'CA-IS3052G', 'tipus': 'CA-IS3052G'},
                                                   n='lábkompatibilis: TI ISO1042BDWVR (LCSC C484409, ~6000 Ft/db) – a CA-IS3050G NEM'),
    ('B0505S-1WR3', 'Converter_DCDC_TRACO_TME_03xxS_05xxS_12xxS_Single_THT'): dict(l={'q': 'B0505S-1WR3', 'tipus': 'B0505S-1WR3'},
                                    n='SIP-4, 1 W; a B1205S / B2405S-1WR3 ugyanerre a footprintre (más buszfeszültséghez)'),
    ('MCP9701AT-E/TT', 'SOT-23'): dict(k=1),
    ('74HCT14D', 'SOIC-14_3.9x8.7mm_P1.27mm'): dict(k=1),
    ('IRFR1205', 'TO-252-2'): dict(k=1),
    ('IRFR120N', 'TO-252-2'): dict(k=1),
    ('RTD14024', 'Relay_SPDT_Schrack-RT1-16A-FormC_RM5mm'): dict(k=1),
    # --- tekercsek, ferritek
    ('6,8µH', 'L_FerroCore_HPI0630'): dict(h='10042809', l={'q': 'SLO0630H6R8MTT', 'tipus': '0630'}),
    ('8,2µH', 'L_FerroCore_HPI0630'): dict(h='10042810', l={'q': 'APS0630M8R2A', 'tipus': '0630'}),
    ('BLM18EG221', 'L_0603_1608Metric'): dict(h='10044935', l={'q': 'BLM18EG221TN1D', 'tipus': 'BLM18EG221'}),
    # --- biztosítékok
    ('0,5A', 'Fuse_1206_3216Metric'): dict(l={'q': '0466.500NRHF', 'tipus': '0466.500'}),
    ('2A', 'Fuse_1206_3216Metric'): dict(l={'q': '0466002.NRHF', 'tipus': '0466002'}),
    ('PTC 0,2A', 'Fuse_1206_3216Metric'): dict(h='10039742', l={'q': '1206 resettable fuse 200mA', 'tok': '1206'}),
    ('10A', 'Fuse_Littelfuse-NANO2-451_453'): dict(l={'q': '0451010.MRL', 'tipus': '0451010'}, vesz=10,
                                                  n='D76: a szalaghoz kisebb is (0451004.MRL, 4 A)'),
    ('15A', 'Fuse_Littelfuse-NANO2-451_453'): dict(l={'q': '0451015.MRL', 'tipus': '0451015'}, n='D99: blokkbiztosíték 10 A-es csatornához'),
    ('20A', 'Fuse_Littelfuse-NANO2-451_453'): dict(l={'q': '0451020.MRL', 'tipus': '0451020'},
                                                  n='D99: F201 – 20 A, a 75 %-os szabállyal tartósan 15 A'),
    # --- csatlakozók
    (None, 'JST_PH_B3B-PH-K_1x03_P2.00mm_Vertical'): dict(h='10049114', l={'q': 'B3B-PH-K-S', 'tipus': 'B3B-PH-K-S'}),
    (None, 'JST_PH_B4B-PH-K_1x04_P2.00mm_Vertical'): dict(l={'q': 'B4B-PH-K-S', 'tipus': 'B4B-PH-K-S'}, vesz=2),
    (None, 'JST_XH_B4B-XH-A_1x04_P2.50mm_Vertical'): dict(h='10041551', l={'q': 'B4B-XH-A', 'tipus': 'B4B-XH-A'}),
    (None, 'PinHeader_1x02_P2.54mm_Vertical'): dict(l=TUSKE, g='tuske', vesz=2, n='40 pólusú, tördelhető (35 tű kell)'),
    (None, 'PinHeader_1x06_P2.54mm_Vertical'): dict(l=TUSKE, g='tuske', vesz=2),
    (None, 'PinHeader_1x07_P2.54mm_Vertical'): dict(l=TUSKE, g='tuske', vesz=2),
    ('HR911105A', 'RJ45_Hanrun_HR911105A_Horizontal'): dict(h='10043564', l={'q': 'HR911105A', 'tipus': 'HR911105A'}, vesz=1,
                                                            n='opcionális (D45)'),
    ('USB-C 16P', 'USB_C_Receptacle_HRO_TYPE-C-31-M-12'): dict(h='10050233', l={'q': 'TYPE-C-31-M-12', 'tipus': 'TYPE-C-31-M-12'}),
    (None, 'SW_SPST_TL3342'): dict(h='10040903', l={'q': 'TS-1187A-B-A-B', 'tipus': 'TS-1187A'},
                                   n='5,1 × 5,1-es, 4 lábú (TS4415/PTS525-típus): lábköz 3,7 mm, a TL3342-footprinten jó'),
    (None, 'TerminalBlock_Phoenix_MKDS-1,5-2_1x02_P5.00mm_Horizontal'): dict(h='10043373', l={'q': 'DG128-5.0-02P', 'tipus': 'DG128-5.0-02P'},
                                                                             n='Degson DG128, 15 A UL / 18 A IEC (J1, J100, J201 – D85)'),
    (None, 'TerminalBlock_Phoenix_MKDS-3-2-5.08_1x02_P5.08mm_Horizontal'): dict(k=1, g='rele-sorkapocs',   # J101–J104
                                                                                n='D83: 5,08 mm-es THT a készletből – a csomagot megnézni (≥ 16 A / 250 V)'),
    (None, 'TerminalBlock_Phoenix_MKDS-1,5-3_1x03_P5.00mm_Horizontal'): dict(h='10052228', l={'q': 'KF128-5.0-3P', 'tipus': 'KF128-5.0-3P'},
                                                                             n='KF128-5.0-3P, 10 A (Hestore) / 24 A (LCSC-adat)'),
    # --- LED-ek
    ('piros', 'LED_0603_1608Metric'): dict(h='10036670', l={'q': '0603 red LED', 'tok': '0603'}),
    ('zöld', 'LED_0603_1608Metric'): dict(k=1),
    ('WS2812B-V5', 'LED_WS2812B_PLCC4_5.0x5.0mm_P3.2mm'): dict(h='10048841', l={'q': 'WS2812B-V5', 'tipus': 'WS2812B-V5'}),
    # --- ellenállások: az LCSC-keresés magától; Hestore-kód, ahol van
    ('0R', 'R_0603_1608Metric'): dict(h='10043634'),
    ('100R', 'R_0603_1608Metric'): dict(h='10051417'),
    ('100k', 'R_0603_1608Metric'): dict(h='10043366', g='100k'),
    ('100k 1%', 'R_0603_1608Metric'): dict(h='10043366', g='100k'),
    ('10R', 'R_0603_1608Metric'): dict(h='10049431', g='10R'),
    ('10R 1%', 'R_0603_1608Metric'): dict(h='10049431', g='10R'),
    ('10k', 'R_0603_1608Metric'): dict(h='10023910', g='10k'),
    ('10k 1%', 'R_0603_1608Metric'): dict(h='10023910', g='10k'),
    ('12,4k 1%', 'R_0603_1608Metric'): dict(h='10049435'),
    ('150k', 'R_0603_1608Metric'): dict(h='10049438'),
    ('1k', 'R_0603_1608Metric'): dict(h='10049434'),
    ('2,2k', 'R_0603_1608Metric'): dict(h='10036842', g='2k2'),
    ('2k2', 'R_0603_1608Metric'): dict(h='10036842', g='2k2'),
    ('200R', 'R_0603_1608Metric'): dict(h='10051418'),
    ('22R', 'R_0603_1608Metric'): dict(h='10023927'),
    ('22k', 'R_0603_1608Metric'): dict(h='10023890'),
    ('330R', 'R_0603_1608Metric'): dict(h='10023883'),
    ('33R', 'R_0603_1608Metric'): dict(h='10023898'),
    ('470k', 'R_0603_1608Metric'): dict(h='10023941'),
    ('47k', 'R_0603_1608Metric'): dict(h='10023901'),
    ('49R9', 'R_0603_1608Metric'): dict(h='10044461'),
    ('4k7', 'R_0603_1608Metric'): dict(h='10031570'),
    ('5,1k', 'R_0603_1608Metric'): dict(h='10036539'),
    ('56k', 'R_0603_1608Metric'): dict(h='10023937'),
    ('10k', 'R_0805_2012Metric'): dict(h='10040338'),
    ('120R', 'R_0805_2012Metric'): dict(h='10027757'),
    ('0R', 'R_1206_3216Metric'): dict(h='10001321'),
    ('1R', 'R_1206_3216Metric'): dict(h='10035914'),
    ('0R', 'R_2512_6332Metric'): dict(h='10037977'),
    ('1m 1%', 'R_Shunt_Vishay_WSK2512_6332Metric_T1.19mm'): dict(h='10037011', l={'R': ('1m', '2512')}, vesz=2,
                                                                 n='2 kivezetésű 2512 – a Kelvin-footprint két-két padját összeforrasztja'),
}

# BOM-on kívüli tételek: (forrás-dict, darab, mire); kesobb = most nem vesszük (D85: a házak később), az összegbe nem számít.
# Programozó (ST-Link) és fejlesztőpanel (Nucleo) kézben van (D85).
EXTRA = [
    (dict(h='10039981', vesz=4, kesobb=1), 4, 'DIN-ház, 4 M: vezérlő, LED-, relé- és bemeneti modul – D73, D100'),
    (dict(l={'q': '2.54mm jumper cap'}, vesz=5), 4, 'jumper a LEZÁRÁS tüskesorokra (JP1)'),
    # kábeloldal (XH-/PH-ház, érintkező): 2026-11-11 óta a Hestore-ról, krimpelés nélkül (az AliExpress a 2026-07-01-es uniós
    # vámmal a duplájába került): buszkábel 10 × XHP-4-CABLE-REV-300 (100.467.04 – XH 4P két végén, „azonos bekötés” = 1→1,
    # fordított csatlakozók, 22 AWG, 30 cm); érzékelőkábel: 15 × SPH-200BK26 (100.406.22 – 20 cm, PH-érintkezővel előre krimpelt,
    # fekete) + 10 × PHR-3 (100.406.23) + 2 × PHR-4 (100.465.85) – 3 db 3P (bemenetek) + 1 db 4P (I²C) az első teszthez
    # 2026-11-10 (Balázs): a LED-blokkbiztosítékokból (F202–F204, NANO² 451) több érték, a szalag ≤ a biztosíték 75 %-a (D99);
    # az LCSC 5-ösével adja → 10 db / érték (a 10 A-es a F202–F204 sorában)
    (dict(l={'q': '0451004.MRL', 'tipus': '0451004'}, vesz=10), 10, 'tartalék blokkbiztosíték 4 A (F202–F204 helyére)'),
    (dict(l={'q': '0451008.MRL', 'tipus': '0451008'}, vesz=10), 10, 'tartalék blokkbiztosíték 8 A (F202–F204 helyére)'),
    (dict(l={'q': '0451015.MRL', 'tipus': '0451015'}, vesz=10), 10, 'tartalék blokkbiztosíték 15 A (F202–F204 helyére)'),
]


def txt(s):
    return re.sub(r'\s+', ' ', html.unescape(re.sub(r'<[^>]+>', ' ', s))).strip()


def oldal(cid, frissit):
    f = os.path.join(CACHE, f'{cid}.html')
    if frissit or not os.path.exists(f):
        time.sleep(1.0)
        req = urllib.request.Request(f'https://www.hestore.hu/prod_{cid}.html', headers={'User-Agent': 'Mozilla/5.0'})
        with urllib.request.urlopen(req, timeout=30) as r, open(f, 'wb') as o:
            o.write(r.read())
    return open(f, encoding='utf-8', errors='replace').read()


def hestore(cid, frissit):
    t = oldal(cid, frissit)
    nev = txt(re.search(r'<h1>(.*?)</h1>', t, re.S).group(1))
    leiras = txt((re.search(r'itemprop="description">(.*?)</span>', t, re.S) or re.search('()', '')).group(1))
    kod = re.search(r'itemprop="sku">([\d.]+)<', t).group(1)
    arak = [(int(q), float(p)) for q, p in re.findall(
        r'<th[^>]*>(\d+)\+</th>\s*<td[^>]*itemprop="offers"[^>]*>.*?<meta itemprop="price" content="([\d.]+)"', t, re.S)]
    i = t.find('Elérhetőség</th>')
    keszlet = '; '.join(f'{txt(a)} {txt(b)}' for a, b in re.findall(
        r'<td>([^<]+)</td>\s*<td align="right"[^>]*>([^<]+)</td>', t[i:i + 1500])) if i >= 0 else '?'
    return dict(kod=kod, nev=f'{nev} – {leiras}', arak=arak, keszlet=keszlet or 'nincs adat')


def egysegar(arak, db):
    p = [a for q, a in arak if q <= db]
    return p[-1] if p else (arak[0][1] if arak else 0.0)


def rc_spec(ert, fp):
    """Ellenállás / kondenzátor LCSC-keresése a BOM-értékből (pl. '10µ/50V', 'C_1210_3225Metric')."""
    tok = fp.split('_')[1]
    if fp.startswith('R_'):
        return {'R': (ert, tok)}
    v = lcsc.ertek(ert)
    m = re.search(r'/([\d.,]+)(k?)V', ert)
    umin = float(m.group(1).replace(',', '.')) * (1000 if m.group(2) else 1) if m else (50 if v <= 1e-7 else 16)
    diel = ('C0G', 'NP0') if v < 1e-9 else ('X7R', 'C0G', 'NP0') if v <= 1e-7 else ('X7R', 'X5R')
    return {'C': (ert, tok, umin, diel)}


def main():
    frissit = '--frissit' in sys.argv
    os.makedirs(CACHE, exist_ok=True)
    bom = {}
    for lap in LAPOK:
        for r in csv.DictReader(open(os.path.join(H, 'bom', f'{lap}.csv'), encoding='utf-8')):
            fp = r['Footprint'].split(':')[-1].replace('_Flipped', '')  # a tükrözött sorkapocs (D106) ugyanaz az alkatrész
            if fp.startswith(('TestPoint', 'SolderJumper')):
                continue
            k = (r['Érték'], fp)
            b = bom.setdefault(k, {'db': 0, 'hol': []})
            b['db'] += int(r['Db'])
            b['hol'].append(f"{lap} {r['Jelölés']}")
    hibak = []
    sorok = {}          # csoportkulcs → összesített sor
    for (ert, fp), b in bom.items():
        f = FORRAS.get((ert, fp)) or FORRAS.get((None, fp))
        if f is None and fp.startswith(('R_0', 'R_1', 'R_2', 'C_0', 'C_1')):
            f = {}
        if f is None:
            hibak.append(f'HIBA: nincs forrás a BOM-tételhez: {ert} / {fp} ({b["db"]} db)')
            continue
        if not any(x in f for x in ('l', 'k', 'ti')) and fp.startswith(('R_', 'C_')):
            f = {**f, 'l': rc_spec(ert, fp)}
        kulcs = f.get('g') or f.get('h') or (f.get('l') and str(f['l'])) or f'{ert}|{fp}'
        s = sorok.setdefault(kulcs, dict(f=f, kell=0, mire=[], megj=[], fps=set()))
        s['kell'] += b['db']
        s['fps'].add(fp)
        s['mire'].append(f'{ert} ×{b["db"]} ({", ".join(b["hol"])})')
        if f.get('n') and f['n'] not in s['megj']:
            s['megj'].append(f['n'])
    for f, db, mire in EXTRA:
        sorok[f.get('h') or str(f.get('l'))] = dict(f=f, kell=db, mire=[mire], megj=[], fps=set())

    ki = []
    for s in sorok.values():
        f, kell = s['f'], s['kell']
        passziv = s['fps'] and all(p.startswith(('R_0', 'R_1', 'R_2', 'C_', 'L_0603')) for p in s['fps'])
        sor = dict(Forrás='', Kód='', Termék='', Kell=kell, Vesz='', Egységár='', Összesen='', Készlet='',
                   Mire='; '.join(s['mire']), Megjegyzés='; '.join(s['megj']), Link='', Alternatíva='')
        if f.get('k'):
            sor['Forrás'] = 'kézben'
            ki.append(sor)
            continue
        # Hestore-ajánlat (bruttó Ft)
        ho = None
        if f.get('h'):
            h = hestore(f['h'], frissit)
            v = f.get('vesz')
            if v is None:
                olcso10 = egysegar(h['arak'], 10) <= 20
                v = (max(10 if olcso10 else 0, kell + 2, math.ceil(kell * 1.2)) if passziv
                     else kell + 1 if egysegar(h['arak'], kell + 1) <= 300 else kell)
            ar = egysegar(h['arak'], v)
            ho = dict(forras='Hestore', kod=h['kod'], nev=h['nev'], db=v, ar=ar * AFA, ossz=ar * v * AFA, keszlet=h['keszlet'],
                      link=f'https://www.hestore.hu/prod_{f["h"]}.html', raktaron=h['keszlet'].startswith('Raktáron'))
        # LCSC-ajánlat (bruttó Ft)
        lo = None
        if f.get('l'):
            v = f.get('vesz') or (max(10, kell + 2, math.ceil(kell * 1.2)) if passziv else kell + 1)
            b = lcsc.lcsc_legjobb(f['l'], v, frissit)
            if b:
                lo = dict(forras='LCSC', kod=b['kod'], nev=f"{b['tipus']} – {b['leiras']}", db=b['db'], ar=b['ar'] * USD_HUF * AFA,
                          ossz=b['ossz'] * USD_HUF * AFA, keszlet=f"LCSC: {b['keszlet']} db", link=b['link'], usd=b['ossz'])
        if f.get('ti'):
            sor['Forrás'] = 'TI-rendelés'
            if lo:
                sor['Alternatíva'] = f"ha nem jön: LCSC {lo['kod']} {lo['nev'][:40]} – {lo['ossz']:.0f} Ft"
            ki.append(sor)
            continue
        jo = [o for o in (ho, lo) if o]
        if not jo:
            hibak.append(f'HIBA: se Hestore, se LCSC: {sor["Mire"][:80]}')
            continue
        best = min(jo, key=lambda o: o['ossz'])
        masik = [o for o in jo if o is not best]
        sor.update(Forrás=best['forras'], Kód=best['kod'], Termék=best['nev'], Vesz=best['db'], Egységár=f"{best['ar']:.1f}",
                   Összesen=f"{best['ossz']:.0f}", Készlet=best['keszlet'], Link=best['link'],
                   Alternatíva='; '.join(f"{o['forras']} {o['kod']}: {o['ossz']:.0f} Ft" for o in masik))
        if f.get('kesobb'):
            sor['Forrás'] = 'később'
        if f.get('opc'):
            sor['Megjegyzés'] = ('opcionális; ' + sor['Megjegyzés']).rstrip('; ')
        if best['forras'] == 'Hestore' and not best['raktaron']:
            sor['Megjegyzés'] = (f'NINCS RAKTÁRON ({best["keszlet"]}); ' + sor['Megjegyzés']).rstrip('; ')
        ki.append(sor)

    for r in ki:                                   # LCSC-n nem kapható / 0 készlet → helyettes (LCSC_CSERE)
        if r['Forrás'] == 'LCSC' and r['Kód'] in LCSC_CSERE:
            uj, mpn = LCSC_CSERE[r['Kód']]
            r['Megjegyzés'] = (f"LCSC-helyettes {mpn} (a JLC-kód {r['Kód']} az LCSC-n nem rendelhető); " + r['Megjegyzés']).rstrip('; ')
            r['Kód'], r['Link'] = uj, f'https://www.lcsc.com/product-detail/{uj}.html'
    for r in ki:                                   # TI-tételek az LCSC-ről (TI_LCSC)
        ert = r['Mire'].split(' ×')[0]
        if r['Forrás'] == 'TI-rendelés' and ert in TI_LCSC:
            kod, db, tipus, usd = TI_LCSC[ert]
            ar = usd * USD_HUF * AFA
            r.update(Forrás='LCSC', Kód=kod, Termék=tipus, Vesz=db, Egységár=f'{ar:.1f}', Összesen=f'{ar * db:.0f}',
                     Készlet='LCSC 11-10: készleten', Link=f'https://www.lcsc.com/product-detail/{kod}.html',
                     Megjegyzés=('a TI-minta helyett (CS3639538 lezárva); ' + r['Megjegyzés']).rstrip('; '))
    for r in ki:                                   # tartalék a nehezen forrasztható tokokból (VESZ_FELULIR)
        if r['Forrás'] == 'LCSC' and r['Kód'] in VESZ_FELULIR:
            r['Vesz'] = VESZ_FELULIR[r['Kód']]
            if r['Egységár']:
                r['Összesen'] = f"{float(r['Egységár']) * r['Vesz']:.0f}"
    rend = {'LCSC': 0, 'Hestore': 1, 'TI-rendelés': 2, 'kézben': 3, 'később': 4}
    ki.sort(key=lambda r: (rend[r['Forrás']], 'opcionális' in r['Megjegyzés'], r['Mire']))
    with open(os.path.join(H, 'bom', 'beszerzes.csv'), 'w', encoding='utf-8', newline='') as o:
        w = csv.DictWriter(o, fieldnames=list(ki[0]), quoting=csv.QUOTE_ALL)
        w.writeheader()
        w.writerows(ki)

    def osszeg(forras, opc):
        return sum(float(r['Összesen']) for r in ki if r['Forrás'] == forras and ('opcionális' in r['Megjegyzés']) == opc)
    for forras in rend:
        print(f'{forras:12s} {sum(1 for r in ki if r["Forrás"] == forras):3d} tétel')
    hs, ls = osszeg('Hestore', False), osszeg('LCSC', False)
    hz = 0 if hs == 0 or hs >= HESTORE_INGYENES else HESTORE_SZALLITAS
    print(f'Hestore: {hs:,.0f} Ft + szállítás {hz:,.0f} Ft · LCSC: {ls:,.0f} Ft (~{ls / AFA / USD_HUF:.1f} USD nettó, 1 USD = {USD_HUF} Ft)'
          f' · összesen {hs + hz + ls:,.0f} Ft bruttó'.replace(',', ' '))
    print(f'opcionális kábeloldal: Hestore {osszeg("Hestore", True):,.0f} Ft, LCSC {osszeg("LCSC", True):,.0f} Ft'.replace(',', ' '))
    # LCSC-kosár: a BOM-eszközükbe feltölthető lista (LCSC-kód, darab, hová)
    with open(os.path.join(H, 'bom', 'lcsc-kosar.csv'), 'w', encoding='utf-8', newline='') as o:
        w = csv.writer(o)
        w.writerow(['LCSC Part Number', 'Quantity', 'Comment'])
        for r in ki:
            if r['Forrás'] == 'LCSC':
                w.writerow([r['Kód'], r['Vesz'], re.sub(r'\s*\(.*?\)', '', r['Mire'])[:60]])
    print(f'később (most nem): {sum(float(r["Összesen"] or 0) for r in ki if r["Forrás"] == "később"):,.0f} Ft'.replace(',', ' '))
    for r in ki:
        if 'NINCS RAKTÁRON' in r['Megjegyzés']:
            print(f'FIGYELEM: {r["Kód"]} {r["Termék"][:50]} – {r["Készlet"]}')
    for h in hibak:
        print(h)
    print('→ bom/beszerzes.csv, bom/lcsc-kosar.csv')
    sys.exit(1 if hibak else 0)


if __name__ == '__main__':
    main()
