# A 3. fejezetből kikerült részletek – hová valók (2026-11-30)

Pali visszajelzése (11-30) és a D139 (terjedelem) nyomán a 3. fejezet rendszerszintű lett: a követelmény és a
rendszerszintű válasz marad benne, a megvalósítás részletei innen a 4–6. fejezetbe kerülnek. A rövidítés előtti
teljes szöveg: `docs/dolgozat-3-fejezet-2026-11-30-elotte.tex` (onnan szó szerint átvehető).

## 4. fejezet – hardvertervezés (#27)
- **LED-modul, kapcsolótranzisztorok vesztesége:** a képlet (vezetési + kapcsolási veszteség, Graovac06 forrás),
  a számpélda (10 A, 13 mΩ melegen, 24 V, 100 ns → 1,3 W + 0,03 W; tízszeres frekvencián +0,3 W), és hogy ebből
  miért 25 kHz. (Régi D3.)
- **EMC-módszerek:** eltolt fázisú kapcsolás (pufferkondenzátor, betápkábel), lassított élek, kis áramhurkok és
  összefüggő földsík, a snubber és a CAN-fojtó helye (csak mérés után ültetve). (Régi D1 második fele.)
- **Érintésvédelem a relémodulon:** ≥ 8 mm kúszóút/légköz, marás a relék alatt, a belső rétegeken sincs réz a
  230 V-os rész körül; a relék megerősített szigetelése. (Régi E1.)
- **Tűzvédelem:** csatornánként ≤ 10 A, összesen ≤ 15 A; a biztosítékok tartósan ~75 %-on; rézfelület +
  átmenőfuratok a FET-ek alatt, rézhuzal a nagyáramú sávokon. (Régi E2.)
- **Biztonságos alapállapot:** a meghajtók lehúzó ellenállásai, a CAN-adók bemenetének bekötése, a relémodul
  tápfeszültség-figyelése (24 V-os relé 12 V-on tiltva). (Régi E3.)
- **Hibás bekötés:** fordított polaritás – tranzisztor a föld ágában; a busz eFuse-a 2 A + túlfeszültség-vágás.
  **Miért csak áramtalanítva bővíthető a lánc** – három ok: nincs előbb érintkező földláb (a CAN-lábakon át folyhat
  áram), a bedugott modul kondenzátorainak töltőárama kioldja az eFuse-t, a nem leválasztott modulok földje a
  busz vékony földvezetékén záródhat. (Régi E4.)
- **A leválasztás kialakulása:** központi 5 V → modulonként izolált CAN + izolált DC-DC kellett volna →
  elhagyva → hibaelemzés: a LED-modulon a tápföld szakadásakor a 15 A a buszon záródhatna → csak a LED-modul
  leválasztva, a relé- és a bemeneti modulon 0 Ω-os áthidalók. (Régi A2 – Pali szerint ez nem rendszerterv; a
  4. fejezetben a végső kialakítás + indoklás, a hibaelemzés legfeljebb egy mondat.)
- **Beépítés:** DIN 43880, 86,5 × 68 mm, 4 modulszélesség (~70 mm); a lánc hosszát az 5 V-os táp esése
  korlátozza (~3 m); csatlakozók felül/alul; a rádiómodul két változata (beépített / külső antennás) ugyanarra a
  helyre, rézmentes terület a beépített antenna alatt; az előlapi LED-ek. (Régi F1–F4.)
- **NYÁK:** 4 réteg, SMD csak felül, a gyártó tervezési szabályai, mérőpontok. (Régi G3.)
- **Bővítési helyek:** a LoRa-modul az Ethernet-vezérlővel közös SPI-n; a relémodul lakatfogós áramváltója (a
  hálózati feszültséget biztonsági okból nem mérjük, a teljesítmény a névleges feszültséggel becsülve); a
  bővítőcsatlakozók (ADC-képes GPIO a vezérlőn, SPI/I²C a modulmagon). (Régi A3.)
- **Modulazonosítás → 4.2 Modulmag** (Balázs, 11-30): a HW-ID sávtáblázat és az osztó ábrája kikerült a 3.3-ból;
  a 3.3 csak annyit mond, hogy a típust egy osztó kódolja, egy érték = „a firmware adja meg”, és a részletek a
  4. fejezetben vannak. A kész LaTeX-részlet (szöveg + circuitikz-ábra + táblázat, `fig:hwid`, `tab:hwid`) lent, a
  fájl végén – a D136 szerint az ábra a 4. fejezetben KiCad-kivágat legyen (R201/R202/C201 a LED-modul lapján;
  az R202 „1%” felirata a KiCad-rajzon a C201-be lóg, a „+3V3” a nyílba – kivágás előtt arrébb tenni).

## 5. fejezet – firmware (#30)
- A halványítás: 16 bites érzeti skála, kitöltés-dithering a PWM lépései között, fokozatos átmenetek,
  villanásmentes bekapcsolás. (Régi D3.)
- A csatornaáramok becslése a közös árammérésből (első felkapcsoláskor mért növekmény, utána a kitöltéssel
  arányosan – D125). (Régi A2.)
- OTA: két firmware-terület, ellenőrzés utáni indítás; a modulok firmware-képei a vezérlő 8 MB-os flashében
  (D137). (Régi C3.)

## 6. fejezet – megvalósítás (#31)
- Beszerzés: összevont rendelés (2026-os uniós vámszabály – forrás kell), a gépi beültetés ~330–550 USD a
  stencil ~7 USD-jével szemben, beültetés a Schönherz Elektronikai Műhely reflow-kemencéjével. (Régi A1.)
- A hibaelemzés, amely a LED-modul leválasztásához vezetett (lásd fent), ha a 6. fejezet a tervezési iterációkról
  is szól.

## 2. fejezet – háttér (#28): amire a 3. fejezet már bemutatás nélkül épít
Megvan: Matter (híd, párosítás), Thread, CAN/CANopen, a mikrovezérlők, Home Assistant/ESPHome, Zigbee.
Hiányzik vagy csak említés:
- **LoRa** (nagy hatótáv, kis adatsebesség; két vezérlő közötti kapcsolat) – a 3. fejezet B2 említi;
- **I²C és RS-485** röviden – a 3.4.1 a CAN-nal veti össze őket;
- **PWM** (kitöltési tényező, frekvencia, halványítás) – a D3 és a 3.4.2 épít rá;
- **OTA-frissítés** – a C3 említi;
- **SELV / érintésvédelem, DIN 43880** – az E1 és az F1 említi (lehet egy-egy mondat a hasonló rendszereknél);
- **EMC** fogalma – a D1 említi.

## Melléklet: a 3.3-ból kivett modulazonosítás-részlet (LaTeX)

```latex
\paragraph{Modulazonosítás.}
Minden modul két azonosítóval rendelkezik. A modul \emph{típusát} a lapon egy ellenállásosztó kódolja: a felső
ellenállás mindig 10~k$\Omega$, a típust az alsó ellenállás értéke adja meg (\ref{fig:hwid}.~ábra). Az osztó feszültségét a
mikrokontroller induláskor megméri, és 16 sávba sorolja; így a firmware a lapból tudja meg, milyen modulon fut.
A sávok kiosztását a \ref{tab:hwid}.~táblázat mutatja. Mivel az osztó és az analóg-digitális átalakító is a
3,3~V-os tápfeszültséghez viszonyít, a mérés a táp ingadozására érzéketlen, és 1\,\%-os ellenállásokkal a sávok
biztonságosan elkülönülnek.

\begin{figure}[htb]
	\centering
	\begin{circuitikz}[scale=0.9, transform shape]
		\draw (0,4) node[vcc]{$+3{,}3$~V}
			to[R, l_=$R_\mathrm{felső}$, a^=$10~\mathrm{k}\Omega$] (0,2)
			to[R, l_=$R_\mathrm{alsó}$, a^=$715~\Omega$] (0,0) node[ground]{};
		\draw (0,2) to[short, *-] (2,2) to[short, *-o] (3.5,2) node[right]{mikrokontroller, ADC};
		\draw (2,2) to[C, l^=$100~\mathrm{nF}$] (2,0) node[ground]{};
	\end{circuitikz}
	\caption{A modultípust kódoló osztó (a LED-modul értékeivel)}
	\label{fig:hwid}
\end{figure}

\begin{table}[htb]
	\centering
	\caption{A modultípus kódolása (a felső ellenállás 10~k$\Omega$)}
	\label{tab:hwid}
	\small
	\begin{tabular}{@{}rlrr@{}}
		\toprule
		Sáv & Modultípus & Alsó ellenállás & Feszültség \\
		\midrule
		0 & hiba (hiányzó vagy zárlatos ellenállás) & -- & 0~V \\
		1 & LED-modul & 715~$\Omega$ & 0,22~V \\
		2 & relémodul, 24~V-os relékkel & 1,54~k$\Omega$ & 0,44~V \\
		3 & bemeneti modul & 2,49~k$\Omega$ & 0,66~V \\
		4 & relémodul, 12~V-os relékkel & 3,65~k$\Omega$ & 0,88~V \\
		5--14 & szabad, későbbi modultípusokhoz & $10~\mathrm{k}\Omega \cdot k/(15-k)$ & $k \cdot 0{,}22$~V \\
		15 & a típust a firmware beállítása adja meg & nincs beültetve & 3,3~V \\
		\bottomrule
	\end{tabular}
\end{table}

A 15.~sáv lehetővé teszi, hogy egy új modul a típusát kódoló ellenállás nélkül, a firmware beállításával is
működjön; ha ilyen beállítás nincs, a modul jelentkezik a buszon, de minden kimenete kikapcsolva marad. Egy
hasonló osztó a lap hardverváltozatát is kódolja.
```
