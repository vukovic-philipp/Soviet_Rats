#include "lang.hpp"

#include <cstdio>
#include <string_view>
#include <unordered_map>

namespace rats::client {
    namespace {
        Lang g_language = Lang::English;
    }

    // English, German, French, Russian, Romanian
    const std::vector<Text>& texts() {
        static const std::vector<Text> list = {
            // --- things and vehicles ---
            {{"cement sack", "Zementsack", "sac de ciment", "мешок цемента", "sac de ciment"}},
            {{"sand", "Sand", "sable", "песок", "nisip"}},
            {{"gravel", "Kies", "gravier", "щебень", "pietriș"}},
            {{"rebar", "Bewehrung", "ferraillage", "арматура", "armătură"}},
            {{"bucket", "Eimer", "seau", "ведро", "găleată"}},
            {{"trowel", "Kelle", "truelle", "кельма", "mistrie"}},
            {{"wall panel", "Wandplatte", "panneau mural", "стеновая панель", "panou de perete"}},
            {{"window panel", "Fensterplatte", "panneau à fenêtre", "панель с окном", "panou cu fereastră"}},
            {{"door panel", "Türplatte", "panneau à porte", "панель с дверью", "panou cu ușă"}},
            {{"floor slab", "Deckenplatte", "dalle", "плита перекрытия", "placă de planșeu"}},
            {{"mortar tub", "Mörtelwanne", "bac à mortier", "корыто с раствором", "cuvă cu mortar"}},
            {{"lamp", "Lampe", "lampe", "лампа", "lampă"}},
            {{"cable plug", "Kabelstecker", "fiche de câble", "вилка кабеля", "ștecher de cablu"}},
            {{"drill", "Bohrmaschine", "perceuse", "дрель", "bormașină"}},
            {{"small mixer", "Mischmaschine", "petite bétonnière", "малая мешалка", "betonieră mică"}},
            {{"mold", "Schalung", "moule", "форма", "cofraj"}},
            {{"mobile crane", "Autokran", "grue mobile", "автокран", "automacara"}},
            {{"cement truck", "Betonmischer", "camion toupie", "бетономешалка", "autobetonieră"}},
            {{"excavator", "Bagger", "pelleteuse", "экскаватор", "excavator"}},
            {{"cargo truck", "Lastwagen", "camion", "грузовик", "camion"}},

            // --- signs in the yard ---
            {{"CEMENT", "ZEMENT", "CIMENT", "ЦЕМЕНТ", "CIMENT"}},
            {{"REBAR", "BEWEHRUNG", "FERRAILLAGE", "АРМАТУРА", "ARMĂTURĂ"}},
            {{"WATER", "WASSER", "EAU", "ВОДА", "APĂ"}},
            {{"SCRAP", "SCHUTT", "GRAVATS", "МУСОР", "MOLOZ"}},
            {{"SAND", "SAND", "SABLE", "ПЕСОК", "NISIP"}},
            {{"GRAVEL", "KIES", "GRAVIER", "ЩЕБЕНЬ", "PIETRIȘ"}},
            {{"recipe 1 : 2 : 2 : 1\ncement %d  sand %d  gravel %d  water %d", "Rezept 1 : 2 : 2 : 1\nZement %d  Sand %d  Kies %d  Wasser %d",
              "recette 1 : 2 : 2 : 1\nciment %d  sable %d  gravier %d  eau %d", "рецепт 1 : 2 : 2 : 1\nцемент %d  песок %d  щебень %d  вода %d",
              "rețetă 1 : 2 : 2 : 1\nciment %d  nisip %d  pietriș %d  apă %d"}},
            {{"mixing %d%%", "mischt %d%%", "malaxage %d%%", "замес %d%%", "se amestecă %d%%"}},
            {{"concrete: %s, quality %d%%", "Beton: %s, Qualität %d%%", "béton : %s, qualité %d%%", "бетон: %s, качество %d%%", "beton: %s, calitate %d%%"}},
            {{"%s mold", "Schalung: %s", "moule : %s", "форма: %s", "cofraj: %s"}},
            {{"CURED: pull the lever", "AUSGEHÄRTET: Hebel ziehen", "DURCI : tirez le levier", "ЗАТВЕРДЕЛО: дёрни рычаг", "ÎNTĂRIT: trage de manetă"}},
            {{"curing %d%%  (jump on it!)", "härtet aus %d%%  (draufspringen!)", "durcissement %d%%  (sautez dessus !)", "твердеет %d%%  (прыгай сверху!)", "se întărește %d%%  (sari pe el!)"}},
            {{"rebar yes   concrete %d/%d", "Bewehrung ja   Beton %d/%d", "ferraillage oui   béton %d/%d", "арматура есть   бетон %d/%d", "armătură da   beton %d/%d"}},
            {{"rebar NO   concrete %d/%d", "Bewehrung NEIN   Beton %d/%d", "ferraillage NON   béton %d/%d", "арматуры НЕТ   бетон %d/%d", "armătură NU   beton %d/%d"}},

            {{"swirl a trowel in it: %d%%", "mit der Kelle umrühren: %d%%", "remuez avec une truelle : %d%%", "размешай кельмой: %d%%", "amestecă cu mistria: %d%%"}},
            {{"new batch: cement %d/%d  sand %d/%d  water %d/%d", "neue Mischung: Zement %d/%d  Sand %d/%d  Wasser %d/%d", "nouvelle gâchée : ciment %d/%d  sable %d/%d  eau %d/%d",
              "новый замес: цемент %d/%d  песок %d/%d  вода %d/%d", "șarjă nouă: ciment %d/%d  nisip %d/%d  apă %d/%d"}},

            // --- order slip ---
            {{"nothing", "nichts", "rien", "ничего", "nimic"}},
            {{"Still needed: %s", "Es fehlen: %s", "Il manque : %s", "Ещё нужно: %s", "Mai trebuie: %s"}},
            {{"Loose panels to mortar: %d", "Lose Platten zu vermörteln: %d", "Panneaux à fixer au mortier : %d", "Панелей без раствора: %d", "Panouri fără mortar: %d"}},
            {{"LATE by %s", "VERSPÄTET: %s", "RETARD : %s", "ОПОЗДАНИЕ %s", "ÎNTÂRZIERE %s"}},
            {{"Time left %s", "Restzeit %s", "Temps restant %s", "Осталось %s", "Timp rămas %s"}},
            {{"Quality %d%% / %d%%", "Qualität %d%% / %d%%", "Qualité %d%% / %d%%", "Качество %d%% / %d%%", "Calitate %d%% / %d%%"}},
            {{"Quality - / %d%%", "Qualität - / %d%%", "Qualité - / %d%%", "Качество - / %d%%", "Calitate - / %d%%"}},
            {{"No deadline. Enjoy the holiday.", "Keine Frist. Schönen Feiertag.", "Pas de délai. Profitez du jour férié.", "Срока нет. С праздником!", "Fără termen. Bucurați-vă de sărbătoare."}},

            // --- prompts ---
            {{"take a cement sack", "Zementsack nehmen", "prendre un sac de ciment", "взять мешок цемента", "ia un sac de ciment"}},
            {{"shovel some sand", "Sand schaufeln", "pelleter du sable", "набрать песка", "ia nisip cu lopata"}},
            {{"scoop some gravel", "Kies schaufeln", "ramasser du gravier", "набрать щебня", "ia pietriș"}},
            {{"take rebar", "Bewehrung nehmen", "prendre du ferraillage", "взять арматуру", "ia armătură"}},
            {{"take a lamp", "Lampe nehmen", "prendre une lampe", "взять лампу", "ia o lampă"}},
            {{"take a cable end from the drum", "Kabelende von der Trommel nehmen", "prendre un bout de câble au touret", "взять конец кабеля с катушки", "ia un capăt de cablu de pe tambur"}},
            {{"run a cable from this lamp", "Kabel von dieser Lampe weiterziehen", "tirer un câble depuis cette lampe", "тянуть кабель от этой лампы", "trage un cablu de la lampa asta"}},
            {{"connect the cable to the mains", "Kabel ans Netz anschließen", "raccorder le câble au réseau", "подключить кабель к сети", "leagă cablul la rețea"}},
            {{"plug the cable in", "Kabel einstecken", "brancher le câble", "воткнуть кабель", "bagă cablul în priză"}},
            {{"wind the cable up again", "Kabel wieder aufwickeln", "rembobiner le câble", "смотать кабель обратно", "înfășoară cablul la loc"}},
            {{"switch the power ON", "Strom EINschalten", "METTRE le courant", "ВКЛЮЧИТЬ ток", "PORNEȘTE curentul"}},
            {{"switch the power OFF", "Strom AUSschalten", "COUPER le courant", "ВЫКЛЮЧИТЬ ток", "OPREȘTE curentul"}},
            {{"[RMB] pin it here   [R] take the last pin back   [LMB] put down   %d m left", "[RMT] hier befestigen   [R] letzte Schelle lösen   [LMT] ablegen   noch %d m",
              "[clic d.] fixer ici   [R] défaire la dernière attache   [clic g.] poser   reste %d m", "[ПКМ] закрепить здесь   [R] снять последнюю скобу   [ЛКМ] положить   осталось %d м",
              "[clic dr.] fixează aici   [R] scoate ultima clemă   [clic st.] pune jos   au rămas %d m"}},
            {{"Drill through walls and ceilings   [LMB] put down   [RMB] throw", "Bohrt durch Wände und Decken   [LMT] ablegen   [RMT] werfen", "Perce murs et plafonds   [clic g.] poser   [clic d.] lancer",
              "Сверлит стены и потолки   [ЛКМ] положить   [ПКМ] бросить", "Găurește pereți și tavane   [clic st.] pune jos   [clic dr.] aruncă"}},
            {{"hold to drill a cable canal", "halten, um einen Kabelkanal zu bohren", "maintenir pour percer un passage de câble", "держать: сверлить канал для кабеля", "ține apăsat ca să găurești un canal de cablu"}},
            {{"lead the cable through the canal", "Kabel durch den Kanal führen", "passer le câble dans le trou", "провести кабель через канал", "trece cablul prin canal"}},
            {{"[R] pull the cable out", "[R] Kabel herausziehen", "[R] débrancher le câble", "[R] выдернуть кабель", "[R] scoate cablul"}},
            {{"[LMB] let go under a ceiling, at the blue ghost   [RMB] throw", "[LMT] unter der Decke loslassen, am blauen Umriss   [RMT] werfen", "[clic g.] lâcher sous le plafond, au fantôme bleu   [clic d.] lancer", "[ЛКМ] отпустить под потолком, у синего контура   [ПКМ] бросить", "[clic st.] dă drumul sub tavan, la conturul albastru   [clic dr.] aruncă"}},
            {{"smoke a %s", "eine %s rauchen", "fumer une %s", "закурить «%s»", "fumează o %s"}},
            {{"fill the bucket with water", "Eimer mit Wasser füllen", "remplir le seau d'eau", "набрать воды в ведро", "umple găleata cu apă"}},
            {{"start the drum", "Trommel starten", "démarrer le tambour", "запустить барабан", "pornește toba"}},
            {{"fill the bucket with concrete", "Eimer mit Beton füllen", "remplir le seau de béton", "набрать бетона в ведро", "umple găleata cu beton"}},
            {{"change mold (now: %s)", "Schalung wechseln (jetzt: %s)", "changer de moule (actuel : %s)", "сменить форму (сейчас: %s)", "schimbă cofrajul (acum: %s)"}},
            {{"demold the %s", "%s ausschalen", "démouler : %s", "снять с формы: %s", "decofrează: %s"}},
            {{"hold to open the steam valve", "halten: Dampfventil öffnen", "maintenir : ouvrir la vanne de vapeur", "удерживай: открыть паровой вентиль", "ține apăsat: deschide robinetul de abur"}},
            {{"scoop up mortar", "Mörtel aufnehmen", "prendre du mortier", "зачерпнуть раствора", "ia mortar"}},
            {{"[RMB] fling mortar at a joint (%d left)   [LMB] put down", "[RMT] Mörtel auf eine Fuge schleudern (noch %d)   [LMT] ablegen", "[clic d.] lancer du mortier sur un joint (reste %d)   [clic g.] poser",
              "[ПКМ] метнуть раствор в стык (осталось %d)   [ЛКМ] положить", "[clic dr.] aruncă mortar într-un rost (au rămas %d)   [clic st.] pune jos"}},
            {{"sit down at the computer", "an den Computer setzen", "s'asseoir à l'ordinateur", "сесть за компьютер", "așază-te la calculator"}},
            {{"try the door", "an der Tür rütteln", "essayer la porte", "подёргать дверь", "încearcă ușa"}},
            {{"drive the %s", "%s fahren", "conduire : %s", "за руль: %s", "condu: %s"}},
            {{"[LMB] let go: the casters brake   [R] turn: %s", "[LMT] loslassen: die Rollen bremsen   [R] drehen: %s", "[clic g.] lâcher : les roulettes freinent   [R] tourner : %s",
              "[ЛКМ] отпустить: колёсики тормозят   [R] повернуть: %s", "[clic st.] dă drumul: rotilele frânează   [R] rotește: %s"}},
            {{"[LMB] put down   [RMB] throw   [R] turn: %s", "[LMT] ablegen   [RMT] werfen   [R] drehen: %s", "[clic g.] poser   [clic d.] lancer   [R] tourner : %s",
              "[ЛКМ] положить   [ПКМ] бросить   [R] повернуть: %s", "[clic st.] pune jos   [clic dr.] aruncă   [R] rotește: %s"}},
            {{"heavy: alone you can only drag it by one side", "schwer: allein kannst du sie nur an einer Seite ziehen", "lourd : seul, on ne peut que le traîner par un côté",
              "тяжело: в одиночку можно только волочить за край", "greu: singur îl poți doar târî de o parte"}},
            {{"[LMB] push the %s", "[LMT] schieben: %s", "[clic g.] pousser : %s", "[ЛКМ] толкать: %s", "[clic st.] împinge: %s"}},
            {{"[LMB] grab the %s", "[LMT] greifen: %s", "[clic g.] saisir : %s", "[ЛКМ] взять: %s", "[clic st.] apucă: %s"}},
            {{"(water)", "(Wasser)", "(eau)", "(вода)", "(apă)"}},
            {{"(concrete)", "(Beton)", "(béton)", "(бетон)", "(beton)"}},
            {{"(empty)", "(leer)", "(vide)", "(пустое)", "(goală)"}},
            {{"(quality %d%%)", "(Qualität %d%%)", "(qualité %d%%)", "(качество %d%%)", "(calitate %d%%)"}},

            // --- at the wheel ---
            {{"BOOM   A/D swing   W/S lower, raise   Shift+W/S extend   Space/Ctrl hook up, down", "AUSLEGER   A/D schwenken   W/S senken, heben   Umschalt+W/S ausfahren   Leertaste/Strg Haken hoch, runter",
              "FLÈCHE   A/D pivoter   W/S baisser, lever   Maj+W/S déployer   Espace/Ctrl crochet haut, bas", "СТРЕЛА   A/D поворот   W/S опустить, поднять   Shift+W/S выдвинуть   Пробел/Ctrl крюк вверх, вниз",
              "BRAȚ   A/D rotire   W/S coboară, ridică   Shift+W/S extinde   Spațiu/Ctrl cârlig sus, jos"}},
            {{"[LMB] release", "[LMT] lösen", "[clic g.] décrocher", "[ЛКМ] отцепить", "[clic st.] desprinde"}},
            {{"[R] turn the load", "[R] Last drehen", "[R] tourner la charge", "[R] повернуть груз", "[R] rotește sarcina"}},
            {{"[LMB] hook what is below", "[LMT] einhaken, was darunter ist", "[clic g.] accrocher ce qui est dessous", "[ЛКМ] зацепить то, что внизу", "[clic st.] agață ce e dedesubt"}},
            {{"CHUTE   A/D swing   hold Space to pour", "RUTSCHE   A/D schwenken   Leertaste halten: gießen", "GOULOTTE   A/D pivoter   maintenir Espace : couler", "ЛОТОК   A/D поворот   держать Пробел: лить", "JGHEAB   A/D rotire   ține Spațiu: toarnă"}},
            {{"[R] start the drum", "[R] Trommel starten", "[R] démarrer la toupie", "[R] запустить барабан", "[R] pornește toba"}},
            {{"ARM   A/D swing   W/S reach   Space/Ctrl up, down", "ARM   A/D schwenken   W/S Reichweite   Leertaste/Strg hoch, runter", "BRAS   A/D pivoter   W/S portée   Espace/Ctrl haut, bas",
              "КОВШ   A/D поворот   W/S вылет   Пробел/Ctrl вверх, вниз", "BRAȚ   A/D rotire   W/S întindere   Spațiu/Ctrl sus, jos"}},
            {{"[LMB] dump the %s", "[LMT] abkippen: %s", "[clic g.] vider : %s", "[ЛКМ] высыпать: %s", "[clic st.] descarcă: %s"}},
            {{"[LMB] dig in a sand or gravel heap", "[LMT] in einem Sand- oder Kieshaufen graben", "[clic g.] creuser dans un tas de sable ou de gravier", "[ЛКМ] копать в куче песка или щебня", "[clic st.] sapă într-o grămadă de nisip sau pietriș"}},
            {{"WASD drive   Space brake", "WASD fahren   Leertaste bremsen", "WASD conduire   Espace freiner", "WASD ехать   Пробел тормоз", "WASD condu   Spațiu frână"}},
            {{"[RMB] drive", "[RMT] fahren", "[clic d.] conduire", "[ПКМ] ехать", "[clic dr.] condu"}},
            {{"[RMB] use the boom", "[RMT] Ausleger bedienen", "[clic d.] utiliser la flèche", "[ПКМ] управлять стрелой", "[clic dr.] folosește brațul"}},
            {{"[RMB] use the chute", "[RMT] Rutsche bedienen", "[clic d.] utiliser la goulotte", "[ПКМ] управлять лотком", "[clic dr.] folosește jgheabul"}},
            {{"[RMB] use the arm", "[RMT] Arm bedienen", "[clic d.] utiliser le bras", "[ПКМ] управлять ковшом", "[clic dr.] folosește brațul"}},
            {{"[H] horn   [L] beacon   [E] get out   [F5] tow home", "[H] Hupe   [L] Rundumleuchte   [E] aussteigen   [F5] abschleppen", "[H] klaxon   [L] gyrophare   [E] descendre   [F5] remorquer", "[H] гудок   [L] маячок   [E] выйти   [F5] эвакуатор", "[H] claxon   [L] girofar   [E] coboară   [F5] tractare"}},

            // --- deaths ---
            {{"FLATTENED BY HOUSING", "VOM WOHNUNGSBAU PLATTGEMACHT", "APLATI PAR LE LOGEMENT", "РАЗДАВЛЕН ЖИЛФОНДОМ", "TURTIT DE LOCUINȚE"}},
            {{"RUN OVER", "ÜBERFAHREN", "ÉCRASÉ", "ПЕРЕЕХАН", "CĂLCAT"}},
            {{"GRAVITY WAS ON TIME", "DIE SCHWERKRAFT WAR PÜNKTLICH", "LA GRAVITÉ ÉTAIT À L'HEURE", "ГРАВИТАЦИЯ ПРИБЫЛА ВОВРЕМЯ", "GRAVITAȚIA A FOST PUNCTUALĂ"}},
            {{"SWIMMING WAS NOT APPROVED", "SCHWIMMEN WAR NICHT GENEHMIGT", "LA BAIGNADE N'ÉTAIT PAS AUTORISÉE", "КУПАНИЕ НЕ СОГЛАСОВАНО", "ÎNOTUL NU A FOST APROBAT"}},
            {{"NOW PART OF THE BUILDING", "JETZT TEIL DES GEBÄUDES", "FAIT DÉSORMAIS PARTIE DU BÂTIMENT", "ТЕПЕРЬ ЧАСТЬ ЗДАНИЯ", "ACUM PARTE DIN CLĂDIRE"}},
            {{"THE PANEL IS UNDAMAGED STOP WELL DONE STOP", "DIE PLATTE IST UNBESCHÄDIGT STOP GUT GEMACHT STOP", "LE PANNEAU EST INTACT STOP BRAVO STOP", "ПАНЕЛЬ НЕ ПОСТРАДАЛА ТЧК МОЛОДЦЫ ТЧК", "PANOUL ESTE INTACT STOP BRAVO STOP"}},
            {{"THE VEHICLE HAD PRIORITY STOP IT ALWAYS HAS STOP", "DAS FAHRZEUG HATTE VORFAHRT STOP DAS HAT ES IMMER STOP", "LE VÉHICULE AVAIT LA PRIORITÉ STOP IL L'A TOUJOURS STOP", "У МАШИНЫ БЫЛО ПРЕИМУЩЕСТВО ТЧК КАК ВСЕГДА ТЧК", "VEHICULUL AVEA PRIORITATE STOP CA ÎNTOTDEAUNA STOP"}},
            {{"LADDERS ARE EXPECTED NEXT YEAR STOP", "LEITERN WERDEN NÄCHSTES JAHR ERWARTET STOP", "LES ÉCHELLES SONT ATTENDUES L'AN PROCHAIN STOP", "ЛЕСТНИЦЫ ОЖИДАЮТСЯ В БУДУЩЕМ ГОДУ ТЧК", "SCĂRILE SUNT AȘTEPTATE LA ANUL STOP"}},
            {{"THE RIVER BELONGS TO THE STATE STOP", "DER FLUSS GEHÖRT DEM STAAT STOP", "LA RIVIÈRE APPARTIENT À L'ÉTAT STOP", "РЕКА ПРИНАДЛЕЖИТ ГОСУДАРСТВУ ТЧК", "RÂUL APARȚINE STATULUI STOP"}},
            {{"PLEASE DO NOT IMPROVE THE RECIPE STOP", "BITTE DAS REZEPT NICHT VERBESSERN STOP", "MERCI DE NE PAS AMÉLIORER LA RECETTE STOP", "ПРОСЬБА НЕ УЛУЧШАТЬ РЕЦЕПТ ТЧК", "VĂ RUGĂM NU ÎMBUNĂTĂȚIȚI REȚETA STOP"}},
            {{"A replacement rat arrives in %d", "Eine Ersatzratte trifft ein in %d", "Un rat de remplacement arrive dans %d", "Сменная крыса прибудет через %d", "Un șobolan de schimb sosește în %d"}},
            {{"rats cannot swim", "Ratten können nicht schwimmen", "les rats ne savent pas nager", "крысы не умеют плавать", "șobolanii nu știu să înoate"}},
            {{"Flattened!", "Plattgemacht!", "Aplati !", "Сбит с ног!", "Turtit!"}},

            // --- inspection ---
            {{"STATE INSPECTION", "STAATLICHE ABNAHME", "INSPECTION D'ÉTAT", "ГОСПРИЁМКА", "INSPECȚIA DE STAT"}},
            {{"%s    quality %d%%    time %s", "%s    Qualität %d%%    Zeit %s", "%s    qualité %d%%    temps %s", "%s    качество %d%%    время %s", "%s    calitate %d%%    timp %s"}},
            {{"EXEMPLARY RATS STOP THE MINISTER WEEPS STOP ONIONS NOT INVOLVED STOP", "VORBILDLICHE RATTEN STOP DER MINISTER WEINT STOP ZWIEBELN NICHT BETEILIGT STOP",
              "RATS EXEMPLAIRES STOP LE MINISTRE PLEURE STOP SANS RAPPORT AVEC LES OIGNONS STOP", "ОБРАЗЦОВЫЕ КРЫСЫ ТЧК МИНИСТР ПЛАЧЕТ ТЧК ЛУК НИ ПРИ ЧЁМ ТЧК", "ȘOBOLANI EXEMPLARI STOP MINISTRUL PLÂNGE STOP CEPELE NU AU LEGĂTURĂ STOP"}},
            {{"BUILDING TECHNICALLY STANDING STOP DO NOT LEAN ON IT STOP", "GEBÄUDE STEHT RECHNERISCH STOP BITTE NICHT ANLEHNEN STOP", "BÂTIMENT TECHNIQUEMENT DEBOUT STOP NE PAS S'Y APPUYER STOP",
              "ЗДАНИЕ ФОРМАЛЬНО СТОИТ ТЧК НЕ ПРИСЛОНЯТЬСЯ ТЧК", "CLĂDIREA STĂ TEHNIC ÎN PICIOARE STOP NU VĂ SPRIJINIȚI DE EA STOP"}},
            {{"ACCEPTABLE STOP FAMILY WILL MOVE IN MONDAY STOP BRING OWN DOORKNOB STOP", "ANNEHMBAR STOP FAMILIE ZIEHT MONTAG EIN STOP TÜRKLINKE IST MITZUBRINGEN STOP",
              "ACCEPTABLE STOP LA FAMILLE EMMÉNAGE LUNDI STOP APPORTER SA POIGNÉE DE PORTE STOP", "ПРИЕМЛЕМО ТЧК СЕМЬЯ ВЪЕЗЖАЕТ В ПОНЕДЕЛЬНИК ТЧК ДВЕРНУЮ РУЧКУ ИМЕТЬ СВОЮ ТЧК", "ACCEPTABIL STOP FAMILIA SE MUTĂ LUNI STOP CLANȚA SE ADUCE DE ACASĂ STOP"}},
            {{"Back to the bureau in %d", "Zurück ins Büro in %d", "Retour au bureau dans %d", "Возвращение в бюро через %d", "Înapoi la birou în %d"}},
            {{"Funeral costs deducted: %s", "Abzug für Bestattungen: %s", "Frais d'obsèques déduits : %s", "Удержано на похороны: %s", "Cheltuieli de înmormântare scăzute: %s"}},

            // --- bureau ---
            {{"ONION-86   MINISTRY OF HOUSING", "ONION-86   WOHNUNGSBAUMINISTERIUM", "ONION-86   MINISTÈRE DU LOGEMENT", "ONION-86   МИНИСТЕРСТВО ЖИЛЬЯ", "ONION-86   MINISTERUL LOCUINȚELOR"}},
            {{"1 SMALL", "1 KLEIN", "1 PETIT", "1 МАЛЫЕ", "1 MICI"}},
            {{"2 MEDIUM", "2 MITTEL", "2 MOYEN", "2 СРЕДНИЕ", "2 MEDII"}},
            {{"3 LARGE", "3 GROSS", "3 GRAND", "3 БОЛЬШИЕ", "3 MARI"}},
            {{"HOLIDAY", "FEIERTAG", "JOUR FÉRIÉ", "ПРАЗДНИК", "SĂRBĂTOARE"}},
            {{"small", "klein", "petit", "малая", "mică"}},
            {{"medium", "mittel", "moyen", "средняя", "medie"}},
            {{"gigantic", "gigantisch", "gigantesque", "гигантская", "gigantică"}},
            {{"4 GIGANTIC", "4 GIGANTISCH", "4 GÉANTS", "4 ГИГАНТЫ", "4 GIGANTICE"}},
            {{"large", "groß", "grand", "большая", "mare"}},
            {{"holiday", "Feiertag", "jour férié", "праздничная", "sărbătoare"}},
            {{"Place", "Ort", "Lieu", "Место", "Loc"}},
            {{"Building", "Gebäude", "Bâtiment", "Здание", "Clădire"}},
            {{"Pay", "Lohn", "Paie", "Оплата", "Plată"}},
            {{"Supplied", "Gestellt", "Fourni", "Выдаётся", "Dotare"}},
            {{"Panels", "Platten", "Panneaux", "Панели", "Panouri"}},
            {{"Concrete", "Beton", "Béton", "Бетон", "Beton"}},
            {{"7. Hang lamps, pin cables along the walls or drill through, then the main switch. Power bites!", "7. Lampen aufhängen, Kabel an Wänden befestigen oder durchbohren, dann Hauptschalter. Strom beißt!",
              "7. Suspendre les lampes, fixer les câbles aux murs ou percer, puis l'interrupteur. Le courant mord !", "7. Повесь лампы, закрепи кабель на стенах или просверли их, потом рубильник. Ток кусается!",
              "7. Atârnă lămpile, fixează cablurile pe pereți sau găurește, apoi întrerupătorul. Curentul mușcă!"}},
            {{"main switch: ON", "Hauptschalter: EIN", "interrupteur général : MARCHE", "рубильник: ВКЛ", "întrerupător general: PORNIT"}},
            {{"main switch: OFF", "Hauptschalter: AUS", "interrupteur général : ARRÊT", "рубильник: ВЫКЛ", "întrerupător general: OPRIT"}},
            {{"LIVE: do not touch", "UNTER STROM: nicht anfassen", "SOUS TENSION : ne pas toucher", "ПОД ТОКОМ: не трогать", "SUB TENSIUNE: nu atinge"}},
            {{"Lamps lit: %d/%d", "Lampen an: %d/%d", "Lampes allumées : %d/%d", "Горит ламп: %d/%d", "Lămpi aprinse: %d/%d"}},
            {{"light", "Licht", "de la lumière", "свет", "lumină"}},
            {{"Light", "Licht", "Éclairage", "Освещение", "Lumină"}},
            {{"Deadline", "Frist", "Délai", "Срок", "Termen"}},
            {{"Quality", "Qualität", "Qualité", "Качество", "Calitate"}},
            {{"%s in %s", "%s in %s", "%s en %s", "%s за %s", "%s în %s"}},
            {{"none, but no deadline either", "keiner, aber auch keine Frist", "aucune, mais pas de délai non plus", "нет, но и срока нет", "niciuna, dar nici termen"}},
            {{"MINISTRY OF HOUSING OF THE SOVIET ONION", "WOHNUNGSBAUMINISTERIUM DER SOWJETZWIEBEL", "MINISTÈRE DU LOGEMENT DE L'OIGNON SOVIÉTIQUE", "МИНИСТЕРСТВО ЖИЛЬЯ СОВЕТСКОГО ЛУКА", "MINISTERUL LOCUINȚELOR AL CEPEI SOVIETICE"}},
            {{"CONTRACT No. %d   -   category: %s", "AUFTRAG Nr. %d   -   Kategorie: %s", "CONTRAT N° %d   -   catégorie : %s", "ДОГОВОР № %d   -   категория: %s", "CONTRACT Nr. %d   -   categorie: %s"}},
            {{"Note", "Hinweis", "Note", "Примечание", "Notă"}},
            {{"an ordinary crane does not reach the top", "ein gewöhnlicher Kran reicht nicht bis oben", "une grue ordinaire n'atteint pas le sommet", "обычный кран не достаёт до верха", "o macara obișnuită nu ajunge până sus"}},
            {{"none", "keine", "aucun", "нет", "niciunul"}},
            {{"at least %d%%", "mindestens %d%%", "au moins %d%%", "не ниже %d%%", "cel puțin %d%%"}},
            {{"as you like", "nach Belieben", "comme il vous plaira", "на ваш вкус", "cum doriți"}},
            {{"fresh air", "frische Luft", "du grand air", "свежий воздух", "aer curat"}},
            {{"signed, the rats", "gezeichnet, die Ratten", "signé, les rats", "подпись, крысы", "semnat, șobolanii"}},
            {{"APPROVED", "GENEHMIGT", "APPROUVÉ", "УТВЕРЖДЕНО", "APROBAT"}},
            {{"SIGNED. Get your hats.", "UNTERSCHRIEBEN. Helme auf.", "SIGNÉ. À vos casques.", "ПОДПИСАНО. Надеть каски.", "SEMNAT. Luați-vă căștile."}},
            {{"reading the contract", "liest den Auftrag", "lit le contrat", "читает договор", "citește contractul"}},
            {{"Choose the next contract at the computer.", "Wählt am Computer den nächsten Auftrag.", "Choisissez le prochain contrat à l'ordinateur.", "Выберите следующий заказ на компьютере.", "Alegeți următorul contract la calculator."}},

            // --- lands ---
            {{"Onion Meadows", "Zwiebelwiesen", "Prairies aux oignons", "Луковые луга", "Pajiștile cu ceapă"}},
            {{"The Far North", "Der hohe Norden", "Le Grand Nord", "Крайний Север", "Nordul îndepărtat"}},
            {{"The Dry Steppe", "Die trockene Steppe", "La steppe aride", "Сухая степь", "Stepa uscată"}},
            {{"Onion City", "Zwiebelstadt", "Oignonville", "Лукоград", "Orașul Cepei"}},
            {{"The Great Onion Bog", "Das große Zwiebelmoor", "Le Grand Marais aux oignons", "Большое луковое болото", "Marea mlaștină cu ceapă"}},
            {{"site in the yard", "Baustelle im Hof", "chantier dans la cour", "стройка во дворе", "șantier în curte"}},
            {{"site %d m from the yard", "Baustelle %d m vom Hof", "chantier à %d m de la cour", "стройка в %d м от двора", "șantier la %d m de curte"}},
            {{"BUILDING SITE", "BAUSTELLE", "CHANTIER", "СТРОЙКА", "ȘANTIER"}},
            {{"PARKING LOT", "PARKPLATZ", "PARKING", "СТОЯНКА", "PARCARE"}},
            {{"%d m", "%d m", "%d m", "%d м", "%d m"}},
            {{"The Bureau", "Das Büro", "Le bureau", "Бюро", "Biroul"}},

            // --- the computer: machines and packing ---
            {{"What will it be, comrade?", "Was darf es sein, Genosse?", "Que désirez-vous, camarade ?", "Чего желаете, товарищ?", "Ce dorești, tovarășe?"}},
            {{"CONTRACTS", "AUFTRÄGE", "CONTRATS", "ЗАКАЗЫ", "CONTRACTE"}},
            {{"MOTOR POOL", "FUHRPARK", "PARC AUTOMOBILE", "АВТОПАРК", "PARC AUTO"}},
            {{"MOTOR SHOP", "FAHRZEUGHANDEL", "MAGASIN D'ENGINS", "МАГАЗИН ТЕХНИКИ", "MAGAZIN DE UTILAJE"}},
            {{"%d of %d finished", "%d von %d erledigt", "%d sur %d terminés", "выполнено %d из %d", "%d din %d terminate"}},
            {{"W/S choose   [E] open   [RMB] stand up", "W/S wählen   [E] öffnen   [RMT] aufstehen", "W/S choisir   [E] ouvrir   [clic d.] se lever", "W/S выбор   [E] открыть   [ПКМ] встать", "W/S alege   [E] deschide   [clic dr.] ridică-te"}},
            {{"W/S contract   A/D category   [E] take the paper   [RMB] back", "W/S Auftrag   A/D Kategorie   [E] Papier nehmen   [RMT] zurück", "W/S contrat   A/D catégorie   [E] prendre le papier   [clic d.] retour", "W/S заказ   A/D категория   [E] взять бумагу   [ПКМ] назад", "W/S contract   A/D categorie   [E] ia hârtia   [clic dr.] înapoi"}},
            {{"W/S choose   A/D shelf   [E] buy one   [RMB] back", "W/S wählen   A/D Regal   [E] eins kaufen   [RMT] zurück", "W/S choisir   A/D rayon   [E] en acheter un   [clic d.] retour", "W/S выбор   A/D полка   [E] купить   [ПКМ] назад", "W/S alege   A/D raft   [E] cumpără unul   [clic dr.] înapoi"}},
            {{"W/S choose   [RMB] back", "W/S wählen   [RMT] zurück", "W/S choisir   [clic d.] retour", "W/S выбор   [ПКМ] назад", "W/S alege   [clic dr.] înapoi"}},
            {{"W/S choose   A/D change   [E] done   [RMB] back", "W/S wählen   A/D ändern   [E] fertig   [RMT] zurück", "W/S choisir   A/D modifier   [E] terminé   [clic d.] retour", "W/S выбор   A/D изменить   [E] готово   [ПКМ] назад", "W/S alege   A/D schimbă   [E] gata   [clic dr.] înapoi"}},
            {{"W/S choose   [E] sign   [RMB] back", "W/S wählen   [E] unterschreiben   [RMT] zurück", "W/S choisir   [E] signer   [clic d.] retour", "W/S выбор   [E] подписать   [ПКМ] назад", "W/S alege   [E] semnează   [clic dr.] înapoi"}},
            {{"W/S choose   [E] pick the machines   [RMB] back", "W/S wählen   [E] Maschinen auswählen   [RMT] zurück", "W/S choisir   [E] choisir les engins   [clic d.] retour", "W/S выбор   [E] выбрать технику   [ПКМ] назад", "W/S alege   [E] alege utilajele   [clic dr.] înapoi"}},
            {{"W/S choose   A/D fewer, more   [E] take along or leave   [RMB] done", "W/S wählen   A/D weniger, mehr   [E] mitnehmen oder dalassen   [RMT] fertig", "W/S choisir   A/D moins, plus   [E] emmener ou laisser   [clic d.] terminé", "W/S выбор   A/D меньше, больше   [E] взять или оставить   [ПКМ] готово", "W/S alege   A/D mai puține, mai multe   [E] ia sau lasă acasă   [clic dr.] gata"}},
            {{"MACHINES FOR THE CONTRACT", "MASCHINEN FÜR DEN AUFTRAG", "ENGINS POUR LE CONTRAT", "ТЕХНИКА ДЛЯ ЗАКАЗА", "UTILAJE PENTRU CONTRACT"}},
            {{"SIGN THE CONTRACT", "AUFTRAG UNTERSCHREIBEN", "SIGNER LE CONTRAT", "ПОДПИСАТЬ ЗАКАЗ", "SEMNEAZĂ CONTRACTUL"}},
            {{"machines", "Maschinen", "engins", "техника", "utilaje"}},
            {{"[E] pack for it    [RMB] put it back", "[E] dafür packen    [RMT] zurücklegen", "[E] préparer le matériel    [clic d.] reposer", "[E] собрать технику    [ПКМ] положить назад", "[E] pregătește utilajele    [clic dr.] pune înapoi"}},
            {{"room for %s, hope", "Platz für %s, Hoffnung", "place pour %s, de l'espoir", "место под: %s, надежда", "loc pentru %s, speranță"}},
            {{"%d km/h", "%d km/h", "%d km/h", "%d км/ч", "%d km/h"}},
            {{"boom %d m, hook %d cm/s", "Ausleger %d m, Haken %d cm/s", "flèche %d m, crochet %d cm/s", "стрела %d м, крюк %d см/с", "braț %d m, cârlig %d cm/s"}},
            {{"drum: %d ingredients, mixes in %d s", "Trommel: %d Zutaten, mischt in %d s", "cuve : %d ingrédients, mélange en %d s", "барабан: %d порций, мешает за %d с", "tambur: %d ingrediente, amestecă în %d s"}},
            {{"bucket: %d sacks", "Schaufel: %d Säcke", "godet : %d sacs", "ковш: %d мешков", "cupă: %d saci"}},
            {{"CRANES", "KRÄNE", "GRUES", "КРАНЫ", "MACARALE"}},
            {{"CEMENT TRUCKS", "BETONMISCHER", "TOUPIES", "БЕТОНОМЕШАЛКИ", "AUTOBETONIERE"}},
            {{"EXCAVATORS", "BAGGER", "PELLETEUSES", "ЭКСКАВАТОРЫ", "EXCAVATOARE"}},
            {{"CARGO TRUCKS", "LASTWAGEN", "CAMIONS", "ГРУЗОВИКИ", "CAMIOANE"}},
            {{"owned: %d", "vorhanden: %d", "possédés : %d", "есть: %d", "deținute: %d"}},
            {{"none yet", "noch keine", "aucun", "ещё нет", "niciunul"}},
            {{"leaves you %s", "es bleiben %s", "il restera %s", "останется: %s", "rămân %s"}},
            {{"%s short", "es fehlen %s", "il manque %s", "не хватает: %s", "lipsesc %s"}},
            {{"%d of %d places taken", "%d von %d Plätzen belegt", "%d places sur %d prises", "занято мест: %d из %d", "%d din %d locuri ocupate"}},
            {{"boom", "Ausleger", "flèche", "стрела", "braț"}},
            {{"hook", "Haken", "crochet", "крюк", "cârlig"}},
            {{"drum", "Trommel", "cuve", "барабан", "tambur"}},
            {{"mixing", "Mischen", "malaxage", "замес", "amestecare"}},
            {{"scoop", "Schaufel", "godet", "ковш", "cupă"}},
            {{"speed", "Tempo", "vitesse", "скорость", "viteză"}},
            {{"%d cm/s", "%d cm/s", "%d cm/s", "%d см/с", "%d cm/s"}},
            {{"%d ingredients", "%d Zutaten", "%d ingrédients", "порций: %d", "%d ingrediente"}},
            {{"%d s", "%d s", "%d s", "%d с", "%d s"}},
            {{"%d sacks", "%d Säcke", "%d sacs", "мешков: %d", "%d saci"}},
            {{"PACKING LIST", "PACKLISTE", "LISTE DE MATÉRIEL", "СПИСОК ПОГРУЗКИ", "LISTĂ DE ECHIPAMENT"}},
            {{"molds", "Schalungen", "moules", "формы", "cofraje"}},
            {{"wide molds (2x1)", "breite Schalungen (2x1)", "moules larges (2x1)", "широкие формы (2x1)", "cofraje late (2x1)"}},
            {{"buckets", "Eimer", "seaux", "вёдра", "găleți"}},
            {{"trowels", "Kellen", "truelles", "кельмы", "mistrii"}},
            {{"Casts two panels in one piece. Needs a crane or four rats.", "Gießt zwei Platten in einem Stück. Braucht einen Kran oder vier Ratten.", "Coule deux panneaux d'un seul bloc. Il faut une grue ou quatre rats.", "Отливает две панели одним куском. Нужен кран или четыре крысы.", "Toarnă două panouri dintr-o bucată. E nevoie de macara sau de patru șobolani."}},
            {{"%d of %d mold places taken", "%d von %d Schalungsplätzen belegt", "%d places de moule sur %d occupées", "занято мест под формы: %d из %d", "%d din %d locuri de cofraj ocupate"}},
            {{"packing", "packt", "prépare le matériel", "собирает технику", "pregătește utilajele"}},
            {{"reading the front page", "liest die Startseite", "lit la page d'accueil", "читает главную страницу", "citește prima pagină"}},
            {{"long-boom crane", "Langarmkran", "grue à longue flèche", "длиннострелый кран", "macara cu braț lung"}},
            {{"jumbo cement truck", "Riesenmischer", "toupie géante", "большая бетономешалка", "autobetonieră uriașă"}},
            {{"deep-scoop excavator", "Tieflöffelbagger", "pelleteuse à grand godet", "экскаватор с большим ковшом", "excavator cu cupă mare"}},
            {{"ultra heavy crane", "Ultraschwerlastkran", "grue ultra-lourde", "сверхтяжёлый кран", "macara ultragrea"}},
            {{"Five sections slide out of its arm: 34 metres. Slow on the road, and it needs room.", "Fünf Teile fahren aus dem Arm: 34 Meter. Langsam auf der Straße, und er braucht Platz.", "Cinq éléments sortent de son bras : 34 mètres. Lente sur la route, et il lui faut de la place.", "Из стрелы выдвигаются пять секций: 34 метра. На дороге медлителен и требует места.", "Cinci secțiuni ies din braț: 34 de metri. Lentă pe drum și are nevoie de loc."}},
            {{"lifts", "hebt", "soulève", "груз", "ridică"}},
            {{"%d kg", "%d kg", "%d kg", "%d кг", "%d kg"}},
            {{"express cargo truck", "Expresslaster", "camion express", "скорый грузовик", "camion expres"}},
            {{"Lifts anything the bureau has ever cast.", "Hebt alles, was das Büro je gegossen hat.", "Soulève tout ce que le bureau a jamais coulé.", "Поднимет всё, что бюро когда-либо отливало.", "Ridică orice a turnat vreodată biroul."}},
            {{"Mixes on the way. Do not fall in.", "Mischt unterwegs. Nicht hineinfallen.", "Mélange en route. Ne pas tomber dedans.", "Мешает на ходу. Внутрь не падать.", "Amestecă pe drum. Nu cădeți înăuntru."}},
            {{"Four sacks of sand in one scoop.", "Vier Säcke Sand auf einmal.", "Quatre sacs de sable d'un coup.", "Четыре мешка песка за один раз.", "Patru saci de nisip dintr-o dată."}},
            {{"Carries panels and molds to the building.", "Bringt Platten und Schalungen zum Bau.", "Porte panneaux et moules jusqu'au bâtiment.", "Возит панели и формы к зданию.", "Duce panouri și cofraje la clădire."}},
            {{"Reaches 21 metres and winds its rope faster.", "Reicht 21 Meter weit und wickelt schneller.", "Porte à 21 mètres et enroule plus vite.", "Достаёт на 21 метр и быстрее мотает трос.", "Ajunge la 21 de metri și trage cablul mai repede."}},
            {{"Half as much again in the drum, and it turns faster.", "Die Trommel fasst anderthalbmal so viel und dreht schneller.", "Moitié plus dans la cuve, et elle tourne plus vite.", "Барабан в полтора раза больше и крутится быстрее.", "Tamburul ține o dată și jumătate și se învârte mai repede."}},
            {{"Eight sacks in one scoop, and quicker on its tracks.", "Acht Säcke auf einmal, und flotter auf den Ketten.", "Huit sacs d'un coup, et plus vif sur ses chenilles.", "Восемь мешков за раз и проворнее на гусеницах.", "Opt saci dintr-o dată și mai iute pe șenile."}},
            {{"The same bed with a much larger engine.", "Dieselbe Ladefläche mit viel größerem Motor.", "Le même plateau avec un bien plus gros moteur.", "Тот же кузов, но мотор намного больше.", "Aceeași platformă cu un motor mult mai mare."}},
            {{"wide wall", "breite Wandplatte", "mur large", "широкая стена", "perete lat"}},
            {{"double window", "Doppelfensterplatte", "double fenêtre", "двойное окно", "fereastră dublă"}},
            {{"double door", "Doppeltürplatte", "double porte", "двойная дверь", "ușă dublă"}},
            {{"wide slab", "breite Deckenplatte", "dalle large", "широкая плита", "placă lată"}},
            {{"stairs", "Treppe", "escalier", "лестница", "scară"}},
            {{"stairwell", "Treppenauge", "trémie d'escalier", "плита с проёмом", "placă cu gol"}},
            {{"wide mold", "breite Schalung", "moule large", "широкая форма", "cofraj lat"}},
            {{"Onion Depot No. 3", "Zwiebellager Nr. 3", "Dépôt d'oignons n° 3", "Луковый склад № 3", "Depozitul de ceapă nr. 3"}},
            {{"ONIONS PREFER THE DARK. NO WINDOWS. WALLS MAY BE CAST IN ONE PIECE. BRING THE WIDE MOLD.", "ZWIEBELN MÖGEN ES DUNKEL. KEINE FENSTER. WÄNDE DÜRFEN AUS EINEM STÜCK SEIN. BREITE SCHALUNG MITBRINGEN.", "LES OIGNONS PRÉFÈRENT LE NOIR. PAS DE FENÊTRES. MURS D'UN SEUL BLOC AUTORISÉS. APPORTEZ LE MOULE LARGE.", "ЛУК ЛЮБИТ ТЕМНОТУ. БЕЗ ОКОН. СТЕНЫ МОЖНО ОТЛИТЬ ОДНИМ КУСКОМ. ВОЗЬМИТЕ ШИРОКУЮ ФОРМУ.", "CEAPA PREFERĂ ÎNTUNERICUL. FĂRĂ FERESTRE. PEREȚII POT FI TURNAȚI DINTR-O BUCATĂ. ADUCEȚI COFRAJUL LAT."}},
            {{"Reading Room for the Night Shift", "Lesesaal für die Nachtschicht", "Salle de lecture de l'équipe de nuit", "Читальня для ночной смены", "Sală de lectură pentru schimbul de noapte"}},
            {{"NIGHT SHIFT READS NEWSPAPER IN THE DARK. RESULTS WERE POOR. BUILD ROOM. HANG LAMP. SWITCH IT ON.", "NACHTSCHICHT LIEST ZEITUNG IM DUNKELN. ERGEBNISSE WAREN DÜRFTIG. RAUM BAUEN. LAMPE AUFHÄNGEN. EINSCHALTEN.", "L'ÉQUIPE DE NUIT LIT LE JOURNAL DANS LE NOIR. RÉSULTATS MÉDIOCRES. BÂTIR UNE PIÈCE. SUSPENDRE UNE LAMPE. L'ALLUMER.", "НОЧНАЯ СМЕНА ЧИТАЕТ ГАЗЕТУ В ТЕМНОТЕ. РЕЗУЛЬТАТЫ СЛАБЫЕ. ПОСТРОИТЬ КОМНАТУ. ПОВЕСИТЬ ЛАМПУ. ВКЛЮЧИТЬ.", "SCHIMBUL DE NOAPTE CITEȘTE ZIARUL PE ÎNTUNERIC. REZULTATE SLABE. CONSTRUIȚI O CAMERĂ. ATÂRNAȚI LAMPA. APRINDEȚI-O."}},
            {{"Substation \"Eternal Onion\"", "Umspannwerk „Ewige Zwiebel“", "Sous-station « Oignon éternel »", "Подстанция «Вечный лук»", "Substația „Ceapa eternă”"}},
            {{"STATION SUPPLIES WHOLE DISTRICT WITH LIGHT. HAS NONE ITSELF. FOUR ROOMS, FOUR LAMPS. DO NOT LICK CABLES.", "WERK VERSORGT GANZEN BEZIRK MIT LICHT. HAT SELBST KEINS. VIER RÄUME, VIER LAMPEN. KABEL NICHT ABLECKEN.", "LA STATION ÉCLAIRE TOUT LE DISTRICT. ELLE-MÊME EST DANS LE NOIR. QUATRE PIÈCES, QUATRE LAMPES. NE PAS LÉCHER LES CÂBLES.", "ПОДСТАНЦИЯ ДАЁТ СВЕТ ВСЕМУ РАЙОНУ. САМА БЕЗ СВЕТА. ЧЕТЫРЕ КОМНАТЫ, ЧЕТЫРЕ ЛАМПЫ. КАБЕЛИ НЕ ЛИЗАТЬ.", "STAȚIA DĂ LUMINĂ ÎNTREGULUI RAION. EA NU ARE DELOC. PATRU CAMERE, PATRU LĂMPI. NU LINGEȚI CABLURILE."}},
            {{"Palace of the Onion Congress", "Palast des Zwiebelkongresses", "Palais du congrès de l'oignon", "Дворец лукового съезда", "Palatul Congresului Cepei"}},
            {{"TEN THOUSAND DELEGATES WILL APPLAUD FOR SIX DAYS. BUILD ROOMS TO REST THE PAWS.", "ZEHNTAUSEND DELEGIERTE KLATSCHEN SECHS TAGE LANG. RÄUME BAUEN, IN DENEN DIE PFOTEN RUHEN.", "DIX MILLE DÉLÉGUÉS APPLAUDIRONT SIX JOURS. CONSTRUIRE DES PIÈCES POUR REPOSER LES PATTES.", "ДЕСЯТЬ ТЫСЯЧ ДЕЛЕГАТОВ БУДУТ ХЛОПАТЬ ШЕСТЬ ДНЕЙ. ПОСТРОИТЬ КОМНАТЫ ДЛЯ ОТДЫХА ЛАП.", "ZECE MII DE DELEGAȚI VOR APLAUDA ȘASE ZILE. CONSTRUIȚI CAMERE PENTRU ODIHNA LĂBUȚELOR."}},
            {{"Long House of Friendship", "Langes Haus der Freundschaft", "Longue maison de l'amitié", "Длинный дом дружбы", "Casa Lungă a Prieteniei"}},
            {{"ALL NATIONS LIVE UNDER ONE ROOF. ROOF IS MISSING. SO IS THE HOUSE.", "ALLE VÖLKER WOHNEN UNTER EINEM DACH. DACH FEHLT. HAUS AUCH.", "TOUS LES PEUPLES VIVENT SOUS UN MÊME TOIT. LE TOIT MANQUE. LA MAISON AUSSI.", "ВСЕ НАРОДЫ ЖИВУТ ПОД ОДНОЙ КРЫШЕЙ. КРЫШИ НЕТ. ДОМА ТОЖЕ.", "TOATE POPOARELE TRĂIESC SUB UN SINGUR ACOPERIȘ. ACOPERIȘUL LIPSEȘTE. CASA LA FEL."}},
            {{"Combine for Heavy Onions", "Kombinat für Schwerzwiebeln", "Combinat des oignons lourds", "Комбинат тяжёлого лука", "Combinatul de Ceapă Grea"}},
            {{"ONIONS HAVE GROWN BEYOND ALL FORMS. ENLARGE THE BUILDING, NOT THE FORMS.", "ZWIEBELN SIND ÜBER ALLE FORMULARE HINAUSGEWACHSEN. GEBÄUDE VERGRÖSSERN, NICHT DIE FORMULARE.", "LES OIGNONS DÉPASSENT TOUS LES FORMULAIRES. AGRANDIR LE BÂTIMENT, PAS LES FORMULAIRES.", "ЛУК ПЕРЕРОС ВСЕ БЛАНКИ. УВЕЛИЧИТЬ ЗДАНИЕ, А НЕ БЛАНКИ.", "CEPELE AU DEPĂȘIT TOATE FORMULARELE. MĂRIȚI CLĂDIREA, NU FORMULARELE."}},
            {{"University of Concrete", "Universität für Beton", "Université du béton", "Университет бетона", "Universitatea Betonului"}},
            {{"PROFESSORS PROVED THAT IT HOLDS. NOW POUR IT.", "PROFESSOREN HABEN BEWIESEN, DASS ES HÄLT. JETZT GIESSEN.", "LES PROFESSEURS ONT PROUVÉ QUE ÇA TIENT. MAINTENANT, COULEZ.", "ПРОФЕССОРА ДОКАЗАЛИ, ЧТО ОН ДЕРЖИТ. ТЕПЕРЬ ЗАЛИВАЙТЕ.", "PROFESORII AU DEMONSTRAT CĂ ȚINE. ACUM TURNAȚI-L."}},
            {{"Tower of the Eighth Plan", "Turm des achten Plans", "Tour du huitième plan", "Башня восьмого плана", "Turnul Planului al Optulea"}},
            {{"SEVEN PLANS WERE FULFILLED ON PAPER. THIS ONE GETS WALLS.", "SIEBEN PLÄNE WURDEN AUF DEM PAPIER ERFÜLLT. DIESER BEKOMMT WÄNDE.", "SEPT PLANS ONT ÉTÉ REMPLIS SUR LE PAPIER. CELUI-CI AURA DES MURS.", "СЕМЬ ПЛАНОВ ВЫПОЛНЕНО НА БУМАГЕ. У ЭТОГО БУДУТ СТЕНЫ.", "ȘAPTE PLANURI AU FOST ÎNDEPLINITE PE HÂRTIE. ACESTA PRIMEȘTE PEREȚI."}},
            {{"Ministry of Everything Else", "Ministerium für alles Übrige", "Ministère de tout le reste", "Министерство всего остального", "Ministerul Tuturor Celorlalte"}},
            {{"NOBODY KNOWS WHAT IT DOES. IT DOES A LOT OF IT. SPARE NO CORRIDOR.", "NIEMAND WEISS, WAS ES TUT. ES TUT VIEL DAVON. AN FLUREN NICHT SPAREN.", "PERSONNE NE SAIT CE QU'IL FAIT. IL EN FAIT BEAUCOUP. NE PAS LÉSINER SUR LES COULOIRS.", "НИКТО НЕ ЗНАЕТ, ЧЕМ ОНО ЗАНИМАЕТСЯ. ЗАНИМАЕТСЯ МНОГО. НА КОРИДОРАХ НЕ ЭКОНОМИТЬ.", "NIMENI NU ȘTIE CE FACE. FACE FOARTE MULT. NU FACEȚI ECONOMIE LA CORIDOARE."}},
            {{"Microdistrict in One House", "Wohnbezirk in einem Haus", "Tout un quartier en une maison", "Микрорайон в одном доме", "Microraion într-o Singură Casă"}},
            {{"ARCHITECT WAS TOLD TO SAVE PAPER. WHOLE DISTRICT IS NOW ONE DRAWING.", "ARCHITEKT SOLLTE PAPIER SPAREN. GANZER BEZIRK IST JETZT EINE ZEICHNUNG.", "L'ARCHITECTE DEVAIT ÉCONOMISER LE PAPIER. TOUT LE QUARTIER TIENT EN UN DESSIN.", "АРХИТЕКТОРУ ВЕЛЕЛИ БЕРЕЧЬ БУМАГУ. ВЕСЬ РАЙОН ТЕПЕРЬ НА ОДНОМ ЧЕРТЕЖЕ.", "ARHITECTULUI I S-A CERUT SĂ FACĂ ECONOMIE DE HÂRTIE. TOT CARTIERUL E ACUM UN SINGUR DESEN."}},
            {{"The Really Large House", "Das wirklich große Haus", "La vraiment grande maison", "По-настоящему большой дом", "Casa cu Adevărat Mare"}},
            {{"MINISTER ASKED FOR A LARGE HOUSE. THEN HE SPREAD HIS ARMS FURTHER.", "MINISTER WÜNSCHTE GROSSES HAUS. DANN BREITETE ER DIE ARME WEITER AUS.", "LE MINISTRE VOULAIT UNE GRANDE MAISON. PUIS IL A ÉCARTÉ LES BRAS DAVANTAGE.", "МИНИСТР ПОПРОСИЛ БОЛЬШОЙ ДОМ. ПОТОМ РАЗВЁЛ РУКИ ЕЩЁ ШИРЕ.", "MINISTRUL A CERUT O CASĂ MARE. APOI ȘI-A ÎNTINS BRAȚELE ȘI MAI MULT."}},
            {{"Communal Stairwell Block B", "Gemeinschaftstreppenhaus Block B", "Cage d'escalier communale, bloc B", "Коммунальный подъезд, блок Б", "Casa scării comunale, blocul B"}},
            {{"STAIRS APPROVED AT LAST. BUILD THEM INSIDE. SCAFFOLD HAS ALREADY BEEN SOLD.", "TREPPE ENDLICH GENEHMIGT. INNEN EINBAUEN. GERÜST IST SCHON VERKAUFT.", "ESCALIER ENFIN APPROUVÉ. LE CONSTRUIRE À L'INTÉRIEUR. L'ÉCHAFAUDAGE EST DÉJÀ VENDU.", "ЛЕСТНИЦА НАКОНЕЦ УТВЕРЖДЕНА. СТРОИТЬ ВНУТРИ. ЛЕСА УЖЕ ПРОДАНЫ.", "SCARA A FOST APROBATĂ ÎN SFÂRȘIT. CONSTRUIȚI-O ÎNĂUNTRU. SCHELA A FOST DEJA VÂNDUTĂ."}},
            // --- playthroughs and settings ---
            {{"(damaged)", "(beschädigt)", "(endommagé)", "(повреждено)", "(deteriorat)"}},
            {{"Play", "Spielen", "Jouer", "Играть", "Joacă"}},
            {{"Continue:  %s", "Weiter:  %s", "Continuer :  %s", "Продолжить:  %s", "Continuă:  %s"}},
            {{"New playthrough", "Neuer Spielstand", "Nouvelle partie", "Новая игра", "Joc nou"}},
            {{"Load a playthrough  (%d)", "Spielstand laden  (%d)", "Charger une partie  (%d)", "Загрузить игру  (%d)", "Încarcă un joc  (%d)"}},
            {{"Join a yard", "Einem Bauhof beitreten", "Rejoindre un chantier", "Войти на стройку", "Intră pe un șantier"}},
            {{"Name:  %s", "Name:  %s", "Nom :  %s", "Название:  %s", "Nume:  %s"}},
            {{"Go to the bureau", "Ins Büro gehen", "Aller au bureau", "В бюро", "Mergi la birou"}},
            {{"Continue this playthrough", "Hier weitermachen", "Continuer cette partie", "Продолжить эту игру", "Continuă acest joc"}},
            {{"Really? It is gone for good!", "Wirklich? Dann ist er weg!", "Vraiment ? C'est définitif !", "Точно? Это навсегда!", "Sigur? Dispare definitiv!"}},
            {{"Delete", "Löschen", "Supprimer", "Удалить", "Șterge"}},
            {{"%d h %d min", "%d Std. %d Min.", "%d h %d min", "%d ч %d мин", "%d h %d min"}},
            {{"This playthrough is damaged or from a newer version of the game.", "Dieser Spielstand ist beschädigt oder stammt aus einer neueren Version.", "Cette partie est endommagée ou vient d'une version plus récente du jeu.", "Это сохранение повреждено или сделано в более новой версии игры.", "Acest joc este deteriorat sau provine dintr-o versiune mai nouă."}},
            {{"There is no such playthrough.", "Diesen Spielstand gibt es nicht.", "Cette partie n'existe pas.", "Такого сохранения нет.", "Nu există un astfel de joc."}},
            {{"Could not delete it.", "Löschen nicht möglich.", "Impossible de la supprimer.", "Не удалось удалить.", "Nu s-a putut șterge."}},
            {{"in the bureau", "im Büro", "au bureau", "в бюро", "la birou"}},
            {{"Standing", "Steht", "Debout", "Стоит", "În picioare"}},
            {{"Contracts", "Aufträge", "Contrats", "Заказы", "Contracte"}},
            {{"Stars", "Sterne", "Étoiles", "Звёзды", "Stele"}},
            {{"Cash", "Kasse", "Caisse", "Касса", "Casă"}},
            {{"Played", "Gespielt", "Temps de jeu", "Сыграно", "Jucat"}},
            {{"Saved", "Gespeichert", "Enregistré", "Сохранено", "Salvat"}},
            {{"%d more above", "%d weitere darüber", "%d de plus au-dessus", "ещё %d выше", "încă %d mai sus"}},
            {{"%d more below", "%d weitere darunter", "%d de plus en dessous", "ещё %d ниже", "încă %d mai jos"}},
            {{"Type to change it, Ctrl+V pastes   Enter confirm   Esc back", "Eintippen oder Strg+V   Enter bestätigen   Esc zurück", "Saisir ou coller avec Ctrl+V   Entrée valider   Échap retour", "Введите или вставьте Ctrl+V   Enter подтвердить   Esc назад", "Scrie sau lipește cu Ctrl+V   Enter confirmă   Esc înapoi"}},
            {{"Up/Down choose   Enter confirm   Esc back", "Hoch/Runter wählen   Enter bestätigen   Esc zurück", "Haut/Bas choisir   Entrée valider   Échap retour", "Вверх/Вниз выбор   Enter подтвердить   Esc назад", "Sus/Jos alege   Enter confirmă   Esc înapoi"}},
            {{"Save", "Speichern", "Enregistrer", "Сохранить", "Salvează"}},
            {{"Saved. It also happens by itself every minute and when you leave.", "Gespeichert. Das geschieht auch jede Minute und beim Verlassen von selbst.", "Enregistré. Cela se fait aussi tout seul chaque minute et en partant.", "Сохранено. Это происходит и само: каждую минуту и при выходе.", "Salvat. Se întâmplă și de la sine, în fiecare minut și la plecare."}},
            {{"Could not save. Is the disk full?", "Speichern nicht möglich. Ist die Platte voll?", "Enregistrement impossible. Le disque est-il plein ?", "Не удалось сохранить. Диск полон?", "Nu s-a putut salva. E discul plin?"}},
            {{"Press the new key or mouse button   Esc keeps the old one", "Neue Taste oder Maustaste drücken   Esc behält die alte", "Appuyez sur la nouvelle touche ou le bouton   Échap garde l'ancienne", "Нажмите новую клавишу или кнопку мыши   Esc оставит старую", "Apasă noua tastă sau butonul de mouse   Esc o păstrează pe cea veche"}},
            {{"Game", "Spiel", "Jeu", "Игра", "Joc"}},
            {{"your name, help, saved files", "dein Name, Hilfe, gespeicherte Dateien", "votre nom, aide, fichiers enregistrés", "ваше имя, справка, файлы", "numele tău, ajutor, fișiere salvate"}},
            {{"Picture", "Bild", "Image", "Изображение", "Imagine"}},
            {{"full screen, smooth edges, shadows, width of view", "Vollbild, glatte Kanten, Schatten, Sichtfeld", "plein écran, bords lisses, ombres, champ de vision", "полный экран, сглаживание, тени, угол обзора", "ecran complet, margini netede, umbre, câmp vizual"}},
            {{"Controls", "Steuerung", "Commandes", "Управление", "Comenzi"}},
            {{"mouse and keys", "Maus und Tasten", "souris et touches", "мышь и клавиши", "mouse și taste"}},
            {{"Really reset? Press again", "Wirklich? Nochmal drücken", "Vraiment ? Appuyez encore", "Точно? Нажмите ещё раз", "Sigur? Apasă din nou"}},
            {{"Reset all settings", "Alles zurücksetzen", "Tout réinitialiser", "Сбросить все настройки", "Resetează toate setările"}},
            {{"everything but name and language", "außer Name und Sprache", "sauf le nom et la langue", "кроме имени и языка", "în afară de nume și limbă"}},
            {{"Your name", "Dein Name", "Votre nom", "Ваше имя", "Numele tău"}},
            {{"type to change it; others see it from the next visit on", "eintippen; andere sehen ihn ab dem nächsten Besuch", "saisissez-le ; visible dès la prochaine visite", "введите новое; другие увидят его в следующий раз", "scrie-l; ceilalți îl văd de la următoarea vizită"}},
            {{"Help at the start", "Hilfe am Anfang", "Aide au début", "Справка в начале", "Ajutor la început"}},
            {{"the card with the steps, F1 on the site", "die Karte mit den Schritten, F1 auf der Baustelle", "la fiche des étapes, F1 sur le chantier", "карточка с шагами, F1 на стройке", "fișa cu pașii, F1 pe șantier"}},
            {{"Open the userData folder", "Ordner userData öffnen", "Ouvrir le dossier userData", "Открыть папку userData", "Deschide dosarul userData"}},
            {{"GAME", "SPIEL", "JEU", "ИГРА", "JOC"}},
            {{"low", "niedrig", "basses", "низкие", "joase"}},
            {{"high", "hoch", "hautes", "высокие", "înalte"}},
            {{"Wait for the screen", "Auf den Bildschirm warten", "Attendre l'écran", "Ждать экран", "Așteaptă ecranul"}},
            {{"no torn pictures (vertical sync)", "keine zerrissenen Bilder (VSync)", "pas d'images déchirées (synchro verticale)", "без разрывов кадра (верт. синхронизация)", "fără imagini rupte (sincronizare verticală)"}},
            {{"Smooth edges", "Glatte Kanten", "Bords lisses", "Сглаживание", "Margini netede"}},
            {{"anti-aliasing; more costs more", "Kantenglättung; mehr kostet mehr", "anticrénelage ; plus, c'est plus lourd", "антиалиасинг; больше — тяжелее", "anti-aliasing; mai mult costă mai mult"}},
            {{"Shadows", "Schatten", "Ombres", "Тени", "Umbre"}},
            {{"Ink outlines", "Tuschekonturen", "Contours à l'encre", "Чернильные контуры", "Contururi de tuș"}},
            {{"Width of view", "Sichtfeld", "Champ de vision", "Угол обзора", "Câmp vizual"}},
            {{"PICTURE", "BILD", "IMAGE", "ИЗОБРАЖЕНИЕ", "IMAGINE"}},
            {{"Keys", "Tasten", "Touches", "Клавиши", "Taste"}},
            {{"choose your own", "selbst belegen", "à votre goût", "назначить свои", "alege-le pe ale tale"}},
            {{"CONTROLS", "STEUERUNG", "COMMANDES", "УПРАВЛЕНИЕ", "COMENZI"}},
            {{"press a key...", "Taste drücken...", "appuyez...", "нажмите...", "apasă o tastă..."}},
            {{"KEYS", "TASTEN", "TOUCHES", "КЛАВИШИ", "TASTE"}},
            {{"Brigade %d", "Brigade %d", "Brigade %d", "Бригада %d", "Brigada %d"}},
            {{"LMB", "LMT", "clic g.", "ЛКМ", "clic st."}},
            {{"RMB", "RMT", "clic d.", "ПКМ", "clic dr."}},
            {{"Forward", "Vorwärts", "Avancer", "Вперёд", "Înainte"}},
            {{"Backward", "Rückwärts", "Reculer", "Назад", "Înapoi"}},
            {{"Left", "Links", "Gauche", "Влево", "Stânga"}},
            {{"Right", "Rechts", "Droite", "Вправо", "Dreapta"}},
            {{"Jump, brake, hook up", "Springen, bremsen, Haken hoch", "Sauter, freiner, lever le crochet", "Прыжок, тормоз, крюк вверх", "Sari, frânează, cârlig sus"}},
            {{"Run", "Rennen", "Courir", "Бег", "Aleargă"}},
            {{"Grab, let go, hook", "Greifen, loslassen, einhaken", "Saisir, lâcher, accrocher", "Взять, отпустить, зацепить", "Apucă, lasă, agață"}},
            {{"Throw, vehicle tool", "Werfen, Fahrzeugwerkzeug", "Lancer, outil du véhicule", "Бросить, орудие машины", "Aruncă, unealta vehiculului"}},
            {{"Use, get in and out", "Benutzen, ein- und aussteigen", "Utiliser, monter et descendre", "Использовать, сесть и выйти", "Folosește, urcă și coboară"}},
            {{"Turn the load", "Last drehen", "Tourner la charge", "Повернуть груз", "Rotește sarcina"}},
            {{"Hook down", "Haken runter", "Descendre le crochet", "Крюк вниз", "Cârlig jos"}},
            {{"Beacon", "Rundumleuchte", "Gyrophare", "Маячок", "Girofar"}},
            {{"Horn", "Hupe", "Klaxon", "Гудок", "Claxon"}},
            {{"Respawn, tow home", "Neu anfangen, abschleppen", "Réapparaître, remorquer", "Возродиться, эвакуатор", "Reapari, tractează acasă"}},
            {{"Help", "Hilfe", "Aide", "Справка", "Ajutor"}},
            // --- contracts ---
            // --- generated contracts (orders.cpp) ---
            {{"Tram Shelter", "Straßenbahn-Unterstand", "Abri de tramway", "Трамвайный навес", "Adăpost de tramvai"}},
            {{"TRAM WAS CANCELLED. SHELTER WAS NOT. LEAVE THE FRONT OPEN.", "STRASSENBAHN WURDE GESTRICHEN. UNTERSTAND NICHT. VORNE OFFEN LASSEN.", "TRAMWAY ANNULÉ. ABRI MAINTENU. LAISSER LA FAÇADE OUVERTE.", "ТРАМВАЙ ОТМЕНЁН. НАВЕС НЕ ОТМЕНЁН. ПЕРЕД ОСТАВИТЬ ОТКРЫТЫМ.", "TRAMVAIUL A FOST ANULAT. ADĂPOSTUL NU. LĂSAȚI FAȚA DESCHISĂ."}},
            {{"Onion Kiosk", "Zwiebelkiosk", "Kiosque à oignons", "Луковый киоск", "Chioșc de ceapă"}},
            {{"CITIZENS QUEUE WITHOUT KNOWING FOR WHAT. GIVE THEM A KIOSK.", "BÜRGER STEHEN SCHLANGE UND WISSEN NICHT, WOFÜR. GEBT IHNEN EINEN KIOSK.", "LES CITOYENS FONT LA QUEUE SANS SAVOIR POURQUOI. DONNEZ-LEUR UN KIOSQUE.", "ГРАЖДАНЕ СТОЯТ В ОЧЕРЕДИ, НЕ ЗНАЯ ЗА ЧЕМ. ДАЙТЕ ИМ КИОСК.", "CETĂȚENII STAU LA COADĂ FĂRĂ SĂ ȘTIE LA CE. DAȚI-LE UN CHIOȘC."}},
            {{"Watchman's Lodge", "Wächterhäuschen", "Loge du gardien", "Сторожка", "Cabina paznicului"}},
            {{"WATCHMAN HAS NOTHING TO WATCH. BUILD LODGE, THEN HE WATCHES LODGE.", "WÄCHTER HAT NICHTS ZU BEWACHEN. HÄUSCHEN BAUEN, DANN BEWACHT ER DAS HÄUSCHEN.", "LE GARDIEN N'A RIEN À GARDER. CONSTRUIRE UNE LOGE ET IL GARDERA LA LOGE.", "СТОРОЖУ НЕЧЕГО СТОРОЖИТЬ. ПОСТРОИТЬ СТОРОЖКУ, БУДЕТ СТОРОЖИТЬ ЕЁ.", "PAZNICUL NU ARE CE PĂZI. CONSTRUIȚI CABINA ȘI VA PĂZI CABINA."}},
            {{"Tool Shed", "Geräteschuppen", "Remise à outils", "Сарай для инструмента", "Magazie de scule"}},
            {{"TOOLS MISSING SINCE SPRING. SHED WILL ATTRACT THEM. NO WINDOWS.", "WERKZEUG SEIT FRÜHLING VERSCHWUNDEN. SCHUPPEN WIRD ES ANLOCKEN. KEINE FENSTER.", "OUTILS DISPARUS DEPUIS LE PRINTEMPS. LA REMISE LES ATTIRERA. PAS DE FENÊTRES.", "ИНСТРУМЕНТ ПРОПАЛ ЕЩЁ ВЕСНОЙ. САРАЙ ЕГО ПРИМАНИТ. БЕЗ ОКОН.", "SCULELE LIPSESC DIN PRIMĂVARĂ. MAGAZIA LE VA ATRAGE. FĂRĂ FERESTRE."}},
            {{"Village Post Office", "Dorfpostamt", "Bureau de poste du village", "Сельская почта", "Poșta din sat"}},
            {{"ALL LETTERS ARRIVE HERE. NONE LEAVE. BUILD ACCORDINGLY.", "ALLE BRIEFE KOMMEN HIER AN. KEINER GEHT WEITER. ENTSPRECHEND BAUEN.", "TOUTES LES LETTRES ARRIVENT ICI. AUCUNE NE REPART. CONSTRUIRE EN CONSÉQUENCE.", "ВСЕ ПИСЬМА ПРИХОДЯТ СЮДА. НИ ОДНО НЕ УХОДИТ. СТРОИТЬ СООТВЕТСТВЕННО.", "TOATE SCRISORILE AJUNG AICI. NICIUNA NU PLEACĂ. CONSTRUIȚI CA ATARE."}},
            {{"Market Stall of Plenty", "Marktstand des Überflusses", "Étal de l'abondance", "Прилавок изобилия", "Taraba belșugului"}},
            {{"PLENTY EXPECTED ANY DAY. STALL MUST BE READY. FRONT STAYS OPEN.", "ÜBERFLUSS WIRD TÄGLICH ERWARTET. STAND MUSS FERTIG SEIN. VORNE BLEIBT OFFEN.", "ABONDANCE ATTENDUE D'UN JOUR À L'AUTRE. L'ÉTAL DOIT ÊTRE PRÊT. FAÇADE OUVERTE.", "ИЗОБИЛИЕ ОЖИДАЕТСЯ СО ДНЯ НА ДЕНЬ. ПРИЛАВОК ДОЛЖЕН БЫТЬ ГОТОВ. ПЕРЕД ОТКРЫТ.", "BELȘUGUL E AȘTEPTAT ZILNIC. TARABA TREBUIE SĂ FIE GATA. FAȚA RĂMÂNE DESCHISĂ."}},
            {{"First Aid Post", "Sanitätsposten", "Poste de secours", "Медпункт", "Punct de prim ajutor"}},
            {{"RATS KEEP FALLING OFF THINGS. BUILD FIRST AID POST. DO NOT FALL OFF IT.", "RATTEN FALLEN STÄNDIG IRGENDWO HERUNTER. SANITÄTSPOSTEN BAUEN. NICHT HERUNTERFALLEN.", "LES RATS N'ARRÊTENT PAS DE TOMBER. CONSTRUIRE POSTE DE SECOURS. NE PAS EN TOMBER.", "КРЫСЫ ПОСТОЯННО ОТКУДА-ТО ПАДАЮТ. ПОСТРОИТЬ МЕДПУНКТ. С НЕГО НЕ ПАДАТЬ.", "ȘOBOLANII CAD MEREU DE PE CÂTE CEVA. CONSTRUIȚI PUNCT DE PRIM AJUTOR. NU CĂDEȚI DE PE EL."}},
            {{"Beekeeper's Cabin", "Imkerhütte", "Cabane de l'apiculteur", "Домик пасечника", "Cabana apicultorului"}},
            {{"BEES HAVE HOUSING. BEEKEEPER DOES NOT. CORRECT THIS.", "BIENEN HABEN WOHNRAUM. IMKER NICHT. BITTE BERICHTIGEN.", "LES ABEILLES SONT LOGÉES. L'APICULTEUR NON. CORRIGER CELA.", "У ПЧЁЛ ЖИЛЬЁ ЕСТЬ. У ПАСЕЧНИКА НЕТ. ИСПРАВИТЬ.", "ALBINELE AU LOCUINȚĂ. APICULTORUL NU. CORECTAȚI."}},
            {{"Village School", "Dorfschule", "École du village", "Сельская школа", "Școala din sat"}},
            {{"CHILDREN HAVE LEARNED EVERYTHING ABOUT MUD. BUILD CLASSROOMS.", "KINDER HABEN ALLES ÜBER SCHLAMM GELERNT. KLASSENZIMMER BAUEN.", "LES ENFANTS SAVENT TOUT SUR LA BOUE. CONSTRUIRE SALLES DE CLASSE.", "ДЕТИ ИЗУЧИЛИ О ГРЯЗИ ВСЁ. ПОСТРОИТЬ КЛАССЫ.", "COPIII AU ÎNVĂȚAT TOTUL DESPRE NOROI. CONSTRUIȚI SĂLI DE CLASĂ."}},
            {{"Public Bathhouse", "Öffentliches Badehaus", "Bains publics", "Общественная баня", "Baia publică"}},
            {{"CITIZENS REPORT SMELL OF ONION. MINISTRY SEES NO PROBLEM. BUILD BATHHOUSE ANYWAY.", "BÜRGER MELDEN ZWIEBELGERUCH. MINISTERIUM SIEHT KEIN PROBLEM. TROTZDEM BADEHAUS BAUEN.", "LES CITOYENS SIGNALENT UNE ODEUR D'OIGNON. LE MINISTÈRE N'Y VOIT AUCUN MAL. CONSTRUIRE LES BAINS QUAND MÊME.", "ГРАЖДАНЕ СООБЩАЮТ О ЗАПАХЕ ЛУКА. МИНИСТЕРСТВО ПРОБЛЕМЫ НЕ ВИДИТ. БАНЮ ВСЁ РАВНО ПОСТРОИТЬ.", "CETĂȚENII SEMNALEAZĂ MIROS DE CEAPĂ. MINISTERUL NU VEDE PROBLEMA. CONSTRUIȚI TOTUȘI BAIA."}},
            {{"Onion Warehouse", "Zwiebellager", "Entrepôt à oignons", "Луковый склад", "Depozit de ceapă"}},
            {{"HARVEST EXCEEDS PLAN. PLAN HAD NO ROOF. KEEP LIGHT OUT.", "ERNTE ÜBERTRIFFT DEN PLAN. PLAN HATTE KEIN DACH. KEIN LICHT HINEINLASSEN.", "LA RÉCOLTE DÉPASSE LE PLAN. LE PLAN N'AVAIT PAS DE TOIT. PAS DE LUMIÈRE.", "УРОЖАЙ ПРЕВЫСИЛ ПЛАН. У ПЛАНА НЕ БЫЛО КРЫШИ. СВЕТ НЕ ПУСКАТЬ.", "RECOLTA DEPĂȘEȘTE PLANUL. PLANUL NU AVEA ACOPERIȘ. FĂRĂ LUMINĂ."}},
            {{"House of Culture", "Kulturhaus", "Maison de la culture", "Дом культуры", "Casa de cultură"}},
            {{"CULTURE ARRIVES BY TRUCK. IT NEEDS A HOUSE. ACCORDION INCLUDED.", "KULTUR KOMMT PER LASTWAGEN. SIE BRAUCHT EIN HAUS. AKKORDEON INBEGRIFFEN.", "LA CULTURE ARRIVE EN CAMION. IL LUI FAUT UNE MAISON. ACCORDÉON COMPRIS.", "КУЛЬТУРУ ПРИВЕЗУТ НА ГРУЗОВИКЕ. ЕЙ НУЖЕН ДОМ. БАЯН ПРИЛАГАЕТСЯ.", "CULTURA SOSEȘTE CU CAMIONUL. ARE NEVOIE DE O CASĂ. ACORDEON INCLUS."}},
            {{"Workers' Hostel", "Arbeiterwohnheim", "Foyer des travailleurs", "Рабочее общежитие", "Cămin muncitoresc"}},
            {{"WORKERS SLEEP IN SHIFTS IN ONE BED. BUILD MORE ROOMS. BED FOLLOWS.", "ARBEITER SCHLAFEN SCHICHTWEISE IN EINEM BETT. MEHR ZIMMER BAUEN. BETT FOLGT.", "LES OUVRIERS DORMENT À TOUR DE RÔLE DANS UN LIT. CONSTRUIRE DES CHAMBRES. LIT SUIVRA.", "РАБОЧИЕ СПЯТ ПОСМЕННО В ОДНОЙ КРОВАТИ. ПОСТРОИТЬ БОЛЬШЕ КОМНАТ. КРОВАТЬ ВЫШЛЕМ.", "MUNCITORII DORM ÎN SCHIMBURI ÎNTR-UN PAT. CONSTRUIȚI MAI MULTE CAMERE. PATUL URMEAZĂ."}},
            {{"Pickling Works", "Einlegewerk", "Conserverie d'oignons", "Засолочный цех", "Fabrica de murături"}},
            {{"ONIONS WISH TO BE PICKLED. NEIGHBOURS WISH FOR WALLS.", "ZWIEBELN MÖCHTEN EINGELEGT WERDEN. NACHBARN MÖCHTEN WÄNDE.", "LES OIGNONS VEULENT DU VINAIGRE. LES VOISINS VEULENT DES MURS.", "ЛУК ЖЕЛАЕТ БЫТЬ ЗАСОЛЕННЫМ. СОСЕДИ ЖЕЛАЮТ СТЕН.", "CEPELE VOR LA MURAT. VECINII VOR PEREȚI."}},
            {{"Repair Workshop", "Reparaturwerkstatt", "Atelier de réparation", "Ремонтная мастерская", "Atelier de reparații"}},
            {{"TRACTOR HAS WAITED SINCE LAST PLAN. BUILD WORKSHOP AROUND IT.", "TRAKTOR WARTET SEIT DEM LETZTEN PLAN. WERKSTATT UM IHN HERUM BAUEN.", "LE TRACTEUR ATTEND DEPUIS LE DERNIER PLAN. CONSTRUIRE L'ATELIER AUTOUR.", "ТРАКТОР ЖДЁТ С ПРОШЛОЙ ПЯТИЛЕТКИ. ПОСТРОИТЬ МАСТЕРСКУЮ ВОКРУГ НЕГО.", "TRACTORUL AȘTEAPTĂ DE LA PLANUL TRECUT. CONSTRUIȚI ATELIERUL ÎN JURUL LUI."}},
            {{"District Polyclinic", "Bezirkspoliklinik", "Polyclinique du district", "Районная поликлиника", "Policlinica raională"}},
            {{"DOCTOR PRESCRIBES FRESH AIR AND CONCRETE. SUPPLY THE CONCRETE.", "ARZT VERSCHREIBT FRISCHE LUFT UND BETON. BETON LIEFERN.", "LE MÉDECIN PRESCRIT AIR FRAIS ET BÉTON. FOURNIR LE BÉTON.", "ВРАЧ ПРОПИСАЛ СВЕЖИЙ ВОЗДУХ И БЕТОН. БЕТОН ОБЕСПЕЧИТЬ.", "DOCTORUL PRESCRIE AER CURAT ȘI BETON. FURNIZAȚI BETONUL."}},
            {{"Residential Block", "Wohnblock", "Immeuble d'habitation", "Жилой дом", "Bloc de locuințe"}},
            {{"NINETY FAMILIES SHARE ONE KITCHEN. THEY NO LONGER SPEAK. BUILD MORE KITCHENS.", "NEUNZIG FAMILIEN TEILEN EINE KÜCHE. SIE REDEN NICHT MEHR. MEHR KÜCHEN BAUEN.", "QUATRE-VINGT-DIX FAMILLES POUR UNE CUISINE. ELLES NE SE PARLENT PLUS. CONSTRUIRE DES CUISINES.", "ДЕВЯНОСТО СЕМЕЙ НА ОДНОЙ КУХНЕ. УЖЕ НЕ РАЗГОВАРИВАЮТ. ПОСТРОИТЬ БОЛЬШЕ КУХОНЬ.", "NOUĂZECI DE FAMILII ÎMPART O BUCĂTĂRIE. NU-ȘI MAI VORBESC. CONSTRUIȚI MAI MULTE BUCĂTĂRII."}},
            {{"Terraced House of Tomorrow", "Terrassenhaus von morgen", "Maison en terrasses de demain", "Террасный дом будущего", "Casa cu terase de mâine"}},
            {{"ARCHITECT DROPPED THE MODEL. MINISTER LIKED IT. BUILD AS DROPPED.", "ARCHITEKT LIESS DAS MODELL FALLEN. MINISTER WAR BEGEISTERT. SO BAUEN.", "L'ARCHITECTE A LAISSÉ TOMBER LA MAQUETTE. LE MINISTRE A AIMÉ. CONSTRUIRE TEL QUEL.", "АРХИТЕКТОР УРОНИЛ МАКЕТ. МИНИСТРУ ПОНРАВИЛОСЬ. СТРОИТЬ КАК УПАЛО.", "ARHITECTUL A SCĂPAT MACHETA. MINISTRULUI I-A PLĂCUT. CONSTRUIȚI AȘA CUM A CĂZUT."}},
            {{"Grand Onion Hotel", "Grandhotel Zwiebel", "Grand Hôtel de l'Oignon", "Гранд-отель «Луковица»", "Marele Hotel Ceapa"}},
            {{"FOREIGN GUEST EXPECTED. ONE. HE MUST SEE MANY WINDOWS.", "AUSLÄNDISCHER GAST ERWARTET. EINER. ER SOLL VIELE FENSTER SEHEN.", "VISITEUR ÉTRANGER ATTENDU. UN SEUL. IL DOIT VOIR BEAUCOUP DE FENÊTRES.", "ОЖИДАЕТСЯ ИНОСТРАННЫЙ ГОСТЬ. ОДИН. ДОЛЖЕН УВИДЕТЬ МНОГО ОКОН.", "SE AȘTEAPTĂ UN OASPETE STRĂIN. UNUL. TREBUIE SĂ VADĂ MULTE FERESTRE."}},
            {{"Institute of Applied Onions", "Institut für angewandte Zwiebeln", "Institut des oignons appliqués", "Институт прикладного луковедения", "Institutul de cepe aplicate"}},
            {{"SCIENTISTS CRY AT WORK. CAUSE UNDER INVESTIGATION. BUILD THEM AN INSTITUTE.", "WISSENSCHAFTLER WEINEN BEI DER ARBEIT. URSACHE WIRD UNTERSUCHT. INSTITUT BAUEN.", "LES SAVANTS PLEURENT AU TRAVAIL. CAUSE À L'ÉTUDE. LEUR CONSTRUIRE UN INSTITUT.", "УЧЁНЫЕ ПЛАЧУТ НА РАБОТЕ. ПРИЧИНА ВЫЯСНЯЕТСЯ. ПОСТРОИТЬ ИМ ИНСТИТУТ.", "SAVANȚII PLÂNG LA SERVICIU. CAUZA SE CERCETEAZĂ. CONSTRUIȚI-LE UN INSTITUT."}},
            {{"Ministry Annex", "Ministeriumsanbau", "Annexe du ministère", "Пристройка министерства", "Anexa ministerului"}},
            {{"MINISTRY OF FORMS HAS RUN OUT OF ROOM FOR FORMS. FORM FOR THIS REQUEST FOLLOWS.", "FORMULARMINISTERIUM HAT KEINEN PLATZ MEHR FÜR FORMULARE. FORMULAR FÜR DIESEN ANTRAG FOLGT.", "LE MINISTÈRE DES FORMULAIRES N'A PLUS DE PLACE POUR SES FORMULAIRES. FORMULAIRE DE DEMANDE SUIVRA.", "МИНИСТЕРСТВУ БЛАНКОВ НЕГДЕ ХРАНИТЬ БЛАНКИ. БЛАНК ЭТОГО ЗАПРОСА ВЫШЛЕМ.", "MINISTERUL FORMULARELOR NU MAI ARE LOC DE FORMULARE. FORMULARUL ACESTEI CERERI URMEAZĂ."}},
            {{"Central Onion Silo", "Zentrales Zwiebelsilo", "Silo central à oignons", "Центральное луковое хранилище", "Silozul central de ceapă"}},
            {{"STRATEGIC RESERVE LIES IN THE OPEN. SPIES HAVE ALREADY WEPT. NO WINDOWS.", "STRATEGISCHE RESERVE LIEGT IM FREIEN. SPIONE HABEN BEREITS GEWEINT. KEINE FENSTER.", "LA RÉSERVE STRATÉGIQUE EST À L'AIR LIBRE. DES ESPIONS ONT DÉJÀ PLEURÉ. PAS DE FENÊTRES.", "СТРАТЕГИЧЕСКИЙ ЗАПАС ЛЕЖИТ ПОД ОТКРЫТЫМ НЕБОМ. ШПИОНЫ УЖЕ ПЛАКАЛИ. БЕЗ ОКОН.", "REZERVA STRATEGICĂ STĂ SUB CERUL LIBER. SPIONII AU PLÂNS DEJA. FĂRĂ FERESTRE."}},
            {{"Sanatorium Healthy Bulb", "Sanatorium Gesunde Knolle", "Sanatorium du Bulbe Sain", "Санаторий «Здоровая луковица»", "Sanatoriul Bulbul Sănătos"}},
            {{"HEROES OF LABOUR NEED REST. NOISE OF CONSTRUCTION WILL SOOTHE THEM.", "HELDEN DER ARBEIT BRAUCHEN RUHE. BAULÄRM WIRD SIE BERUHIGEN.", "LES HÉROS DU TRAVAIL ONT BESOIN DE REPOS. LE BRUIT DU CHANTIER LES APAISERA.", "ГЕРОЯМ ТРУДА НУЖЕН ОТДЫХ. ШУМ СТРОЙКИ ИХ УСПОКОИТ.", "EROII MUNCII AU NEVOIE DE ODIHNĂ. ZGOMOTUL ȘANTIERULUI ÎI VA LINIȘTI."}},
            {{"Monument to the Unknown Rat", "Denkmal der unbekannten Ratte", "Monument au rat inconnu", "Памятник неизвестной крысе", "Monumentul șobolanului necunoscut"}},
            {{"MONUMENT MUST BE HABITABLE. HOUSING PLAN IS BEHIND. COMBINE BOTH.", "DENKMAL MUSS BEWOHNBAR SEIN. WOHNUNGSPLAN IST IM RÜCKSTAND. BEIDES VERBINDEN.", "LE MONUMENT DOIT ÊTRE HABITABLE. LE PLAN LOGEMENT EST EN RETARD. COMBINER LES DEUX.", "ПАМЯТНИК ДОЛЖЕН БЫТЬ ЖИЛЫМ. ЖИЛИЩНЫЙ ПЛАН ОТСТАЁТ. СОВМЕСТИТЬ.", "MONUMENTUL TREBUIE SĂ FIE LOCUIBIL. PLANUL DE LOCUINȚE E ÎN URMĂ. COMBINAȚI-LE."}},
            {{"PLOT IS ACROSS THE RIVER.", "BAUPLATZ LIEGT ÜBER DEM FLUSS.", "LE TERRAIN EST DE L'AUTRE CÔTÉ DU FLEUVE.", "УЧАСТОК ЗА РЕКОЙ.", "TERENUL E PESTE RÂU."}},
            {{"SITE IS DOWN THE ROAD. BRING EVERYTHING ALONG.", "BAUSTELLE LIEGT DIE STRASSE HINUNTER. ALLES SELBST MITBRINGEN.", "LE CHANTIER EST PLUS LOIN SUR LA ROUTE. TOUT EST À APPORTER.", "СТРОЙКА ДАЛЬШЕ ПО ДОРОГЕ. ВСЁ ПРИВОЗИТЬ С СОБОЙ.", "ȘANTIERUL E MAI JOS PE DRUM. ADUCEȚI TOTUL CU VOI."}},
            {{"HURRY.", "BEEILUNG.", "FAITES VITE.", "СРОЧНО.", "GRĂBIȚI-VĂ."}},
            {{"NO EXCUSES.", "KEINE AUSREDEN.", "PAS D'EXCUSES.", "ОТГОВОРКИ НЕ ПРИНИМАЮТСЯ.", "FĂRĂ SCUZE."}},
            {{"DO NOT REPLY.", "NICHT ANTWORTEN.", "NE PAS RÉPONDRE.", "НЕ ОТВЕЧАТЬ.", "NU RĂSPUNDEȚI."}},
            {{"PHOTOGRAPHER ARRIVES FRIDAY.", "FOTOGRAF KOMMT AM FREITAG.", "LE PHOTOGRAPHE ARRIVE VENDREDI.", "ФОТОГРАФ ПРИЕДЕТ В ПЯТНИЦУ.", "FOTOGRAFUL VINE VINERI."}},
            {{"LAST BRIGADE SENDS REGARDS FROM HOSPITAL.", "LETZTE BRIGADE GRÜSST AUS DEM KRANKENHAUS.", "LA BRIGADE PRÉCÉDENTE VOUS SALUE DE L'HÔPITAL.", "ПРОШЛАЯ БРИГАДА ШЛЁТ ПРИВЕТ ИЗ БОЛЬНИЦЫ.", "BRIGADA TRECUTĂ VĂ SALUTĂ DIN SPITAL."}},
            {{"ONIONS ARE COUNTING ON YOU.", "DIE ZWIEBELN ZÄHLEN AUF EUCH.", "LES OIGNONS COMPTENT SUR VOUS.", "ЛУК НА ВАС НАДЕЕТСЯ.", "CEPELE SE BAZEAZĂ PE VOI."}},
            {{"PREVIOUS TELEGRAM WAS A MISTAKE.", "VORIGES TELEGRAMM WAR EIN IRRTUM.", "LE TÉLÉGRAMME PRÉCÉDENT ÉTAIT UNE ERREUR.", "ПРЕДЫДУЩАЯ ТЕЛЕГРАММА БЫЛА ОШИБКОЙ.", "TELEGRAMA ANTERIOARĂ A FOST O GREȘEALĂ."}},
            {{"NEW", "NEU", "NOUVEAU", "НОВЫЙ", "NOU"}},
            {{"%s No. %d", "%s Nr. %d", "%s n° %d", "%s № %d", "%s nr. %d"}},
            {{"Norm No. 1: The Bus Shelter of the People", "Norm Nr. 1: Das Wartehäuschen des Volkes", "Norme n° 1 : l'abribus du peuple", "Норма № 1: Народная остановка", "Norma nr. 1: Stația poporului"}},
            {{"COMRADES WAIT IN RAIN. BUILD SHELTER. THREE WALLS, ONE ROOF.", "GENOSSEN WARTEN IM REGEN. UNTERSTAND BAUEN. DREI WÄNDE, EIN DACH.", "CAMARADES ATTENDENT SOUS LA PLUIE. CONSTRUIRE ABRI. TROIS MURS, UN TOIT.",
              "ТОВАРИЩИ ЖДУТ ПОД ДОЖДЁМ. ПОСТРОИТЬ НАВЕС. ТРИ СТЕНЫ, ОДНА КРЫША.", "TOVARĂȘII AȘTEAPTĂ ÎN PLOAIE. CONSTRUIȚI ADĂPOST. TREI PEREȚI, UN ACOPERIȘ."}},
            {{"Housing Unit \"Little Bulb\"", "Wohneinheit „Zwiebelchen“", "Logement « Petit Bulbe »", "Жилой модуль «Луковка»", "Locuința „Cepșoara”"}},
            {{"FAMILY OF SIX DELIGHTED TO RECEIVE ONE ROOM. INCLUDE DOOR. WINDOW ALSO.", "SECHSKÖPFIGE FAMILIE FREUT SICH AUF EIN ZIMMER. TÜR EINPLANEN. FENSTER AUCH.", "FAMILLE DE SIX RAVIE DE RECEVOIR UNE PIÈCE. PRÉVOIR PORTE. FENÊTRE AUSSI.",
              "СЕМЬЯ ИЗ ШЕСТИ В ВОСТОРГЕ ОТ ОДНОЙ КОМНАТЫ. ПРЕДУСМОТРЕТЬ ДВЕРЬ. ОКНО ТОЖЕ.", "FAMILIE DE ȘASE ÎNCÂNTATĂ DE O CAMERĂ. INCLUDEȚI UȘĂ. ȘI FEREASTRĂ."}},
            {{"Communal Stairwell Block A", "Gemeinschaftstreppenhaus Block A", "Cage d'escalier commune, bloc A", "Общий подъезд, корпус А", "Casa scării comune, blocul A"}},
            {{"STAIRS NOT YET APPROVED. BUILD TWO ROOMS ANYWAY. ONIONS MUST STAY DRY.", "TREPPE NOCH NICHT GENEHMIGT. TROTZDEM ZWEI ZIMMER BAUEN. ZWIEBELN MÜSSEN TROCKEN BLEIBEN.", "ESCALIER PAS ENCORE APPROUVÉ. CONSTRUIRE DEUX PIÈCES QUAND MÊME. LES OIGNONS DOIVENT RESTER AU SEC.",
              "ЛЕСТНИЦА ЕЩЁ НЕ УТВЕРЖДЕНА. ВСЁ РАВНО СТРОИТЬ ДВЕ КОМНАТЫ. ЛУК ДОЛЖЕН БЫТЬ СУХИМ.", "SCARA NU ESTE ÎNCĂ APROBATĂ. CONSTRUIȚI TOTUȘI DOUĂ CAMERE. CEPELE TREBUIE SĂ STEA USCATE."}},
            {{"Five-Year Plan in One Afternoon", "Fünfjahresplan an einem Nachmittag", "Plan quinquennal en un après-midi", "Пятилетка за полдня", "Planul cincinal într-o după-amiază"}},
            {{"TWO FLOORS. FOUR ROOMS. MINISTER VISITS AT SUPPER. NO EXCUSES.", "ZWEI STOCKWERKE. VIER ZIMMER. MINISTER KOMMT ZUM ABENDESSEN. KEINE AUSREDEN.", "DEUX ÉTAGES. QUATRE PIÈCES. LE MINISTRE PASSE AU SOUPER. AUCUNE EXCUSE.",
              "ДВА ЭТАЖА. ЧЕТЫРЕ КОМНАТЫ. МИНИСТР БУДЕТ К УЖИНУ. ОТГОВОРКИ НЕ ПРИНИМАЮТСЯ.", "DOUĂ ETAJE. PATRU CAMERE. MINISTRUL VINE LA CINĂ. FĂRĂ SCUZE."}},
            {{"Dacha for the Deputy Onion", "Datscha für die Vizezwiebel", "Datcha pour l'oignon adjoint", "Дача для заместителя Лука", "Dacea pentru ceapa adjunctă"}},
            {{"DEPUTY REQUIRES PEACE AND QUIET. PLOT IS ACROSS THE RIVER. ROOF BY SUNSET. BRING THE CRANE.", "STELLVERTRETER BRAUCHT RUHE. GRUNDSTÜCK LIEGT JENSEITS DES FLUSSES. DACH BIS SONNENUNTERGANG. KRAN MITBRINGEN.",
              "L'ADJOINT EXIGE LE CALME. TERRAIN DE L'AUTRE CÔTÉ DE LA RIVIÈRE. TOIT AVANT LE COUCHER DU SOLEIL. APPORTER LA GRUE.", "ЗАМЕСТИТЕЛЮ НУЖЕН ПОКОЙ. УЧАСТОК ЗА РЕКОЙ. КРЫША К ЗАКАТУ. КРАН ВЗЯТЬ С СОБОЙ.",
              "ADJUNCTUL ARE NEVOIE DE LINIȘTE. TERENUL E PESTE RÂU. ACOPERIȘ PÂNĂ LA APUS. ADUCEȚI MACARAUA."}},
            {{"Free Yard", "Freie Baustelle", "Chantier libre", "Свободная стройка", "Șantier liber"}},
            {{"NO ORDERS TODAY. THE MINISTRY IS ON HOLIDAY. BUILD WHAT YOU LIKE.", "HEUTE KEINE AUFTRÄGE. DAS MINISTERIUM HAT FEIERTAG. BAUT, WAS IHR WOLLT.", "PAS DE COMMANDE AUJOURD'HUI. LE MINISTÈRE EST EN CONGÉ. CONSTRUISEZ CE QUE VOUS VOULEZ.",
              "СЕГОДНЯ БЕЗ ЗАКАЗОВ. У МИНИСТЕРСТВА ПРАЗДНИК. СТРОЙТЕ, ЧТО ХОТИТЕ.", "AZI FĂRĂ COMENZI. MINISTERUL E ÎN SĂRBĂTOARE. CONSTRUIȚI CE VREȚI."}},
            {{"Warming Hut No. 7", "Wärmestube Nr. 7", "Refuge chauffé n° 7", "Пункт обогрева № 7", "Baraca de încălzire nr. 7"}},
            {{"METEOROLOGIST REPORTS IT IS COLD. MINISTRY CONFIRMS. BUILD HIM A ROOM.", "METEOROLOGE MELDET KÄLTE. MINISTERIUM BESTÄTIGT. BAUT IHM EIN ZIMMER.", "LE MÉTÉOROLOGUE SIGNALE QU'IL FAIT FROID. LE MINISTÈRE CONFIRME. CONSTRUISEZ-LUI UNE PIÈCE.",
              "МЕТЕОРОЛОГ СООБЩАЕТ, ЧТО ХОЛОДНО. МИНИСТЕРСТВО ПОДТВЕРЖДАЕТ. ПОСТРОИТЬ ЕМУ КОМНАТУ.", "METEOROLOGUL RAPORTEAZĂ CĂ E FRIG. MINISTERUL CONFIRMĂ. CONSTRUIȚI-I O CAMERĂ."}},
            {{"Bus Stop Where No Bus Goes", "Haltestelle, an der kein Bus hält", "Arrêt de bus sans bus", "Остановка, куда не ходит автобус", "Stația unde nu vine autobuzul"}},
            {{"ROAD ARRIVES NEXT DECADE. PASSENGERS ALREADY QUEUEING. BUILD WIDE SHELTER.", "STRASSE KOMMT IM NÄCHSTEN JAHRZEHNT. FAHRGÄSTE STEHEN SCHON AN. BREITEN UNTERSTAND BAUEN.", "LA ROUTE ARRIVE DANS DIX ANS. LES PASSAGERS FONT DÉJÀ LA QUEUE. CONSTRUIRE UN LARGE ABRI.",
              "ДОРОГА БУДЕТ ЧЕРЕЗ ДЕСЯТЬ ЛЕТ. ПАССАЖИРЫ УЖЕ В ОЧЕРЕДИ. СТРОИТЬ ШИРОКИЙ НАВЕС.", "DRUMUL VINE ÎN DECENIUL VIITOR. PASAGERII STAU DEJA LA COADĂ. CONSTRUIȚI ADĂPOST LARG."}},
            {{"Polar Station Onion-4", "Polarstation Zwiebel-4", "Station polaire Oignon-4", "Полярная станция «Лук-4»", "Stația polară Ceapa-4"}},
            {{"THREE ROOMS BELOW. ONE ROOM ABOVE FOR LOOKING AT SNOW. SNOW WILL BE PROVIDED.", "UNTEN DREI ZIMMER. OBEN EINES ZUM SCHNEE ANSEHEN. SCHNEE WIRD GESTELLT.", "TROIS PIÈCES EN BAS. UNE EN HAUT POUR REGARDER LA NEIGE. LA NEIGE SERA FOURNIE.",
              "ВНИЗУ ТРИ КОМНАТЫ. НАВЕРХУ ОДНА, ЧТОБЫ СМОТРЕТЬ НА СНЕГ. СНЕГ БУДЕТ ПРЕДОСТАВЛЕН.", "TREI CAMERE JOS. UNA SUS PENTRU PRIVIT ZĂPADA. ZĂPADA VA FI FURNIZATĂ."}},
            {{"Canteen of the Cosmonaut Onions", "Kantine der Kosmonautenzwiebeln", "Cantine des oignons cosmonautes", "Столовая космических луковиц", "Cantina cepelor cosmonaute"}},
            {{"COSMONAUTS LAND HUNGRY. THREE ROOMS, ONE KITCHEN. SOUP IS ONION.", "KOSMONAUTEN LANDEN HUNGRIG. DREI RÄUME, EINE KÜCHE. ES GIBT ZWIEBELSUPPE.", "LES COSMONAUTES ATTERRISSENT AFFAMÉS. TROIS PIÈCES, UNE CUISINE. SOUPE À L'OIGNON.",
              "КОСМОНАВТЫ ПРИЗЕМЛЯЮТСЯ ГОЛОДНЫМИ. ТРИ КОМНАТЫ, ОДНА КУХНЯ. СУП ЛУКОВЫЙ.", "COSMONAUȚII ATERIZEAZĂ FLĂMÂNZI. TREI CAMERE, O BUCĂTĂRIE. SUPA E DE CEAPĂ."}},
            {{"Microdistrict Block K-4", "Mikrorajon Block K-4", "Microdistrict, bloc K-4", "Микрорайон, корпус К-4", "Microraion, blocul K-4"}},
            {{"FOUR FLOORS. EIGHT FLATS. EIGHTY FAMILIES ALREADY HAVE THE KEYS. HURRY.", "VIER STOCKWERKE. ACHT WOHNUNGEN. ACHTZIG FAMILIEN HABEN SCHON DIE SCHLÜSSEL. BEEILUNG.", "QUATRE ÉTAGES. HUIT APPARTEMENTS. QUATRE-VINGTS FAMILLES ONT DÉJÀ LES CLÉS. VITE.",
              "ЧЕТЫРЕ ЭТАЖА. ВОСЕМЬ КВАРТИР. КЛЮЧИ УЖЕ У ВОСЬМИДЕСЯТИ СЕМЕЙ. СПЕШИТЕ.", "PATRU ETAJE. OPT APARTAMENTE. OPTZECI DE FAMILII AU DEJA CHEILE. GRĂBIȚI-VĂ."}},
            {{"House of a Thousand Onions", "Haus der tausend Zwiebeln", "Maison aux mille oignons", "Дом тысячи луковиц", "Casa celor o mie de cepe"}},
            {{"FIVE FLOORS IN THE STEPPE. VISIBLE FROM SPACE IF SPACE LOOKS CLOSELY.", "FÜNF STOCKWERKE IN DER STEPPE. AUS DEM ALL SICHTBAR, WENN DAS ALL GENAU HINSIEHT.", "CINQ ÉTAGES DANS LA STEPPE. VISIBLE DEPUIS L'ESPACE SI L'ESPACE REGARDE BIEN.",
              "ПЯТЬ ЭТАЖЕЙ В СТЕПИ. ВИДНО ИЗ КОСМОСА, ЕСЛИ КОСМОС ПРИГЛЯДИТСЯ.", "CINCI ETAJE ÎN STEPĂ. VIZIBIL DIN SPAȚIU DACĂ SPAȚIUL SE UITĂ ATENT."}},
            {{"The Northern Colossus", "Der nördliche Koloss", "Le colosse du Nord", "Северный колосс", "Colosul nordului"}},
            {{"FIVE FLOORS, FIFTEEN ROOMS. BEARS HAVE BEEN INFORMED. HISTORY IS WATCHING. BRING GLOVES.", "FÜNF STOCKWERKE, FÜNFZEHN ZIMMER. BÄREN SIND INFORMIERT. DIE GESCHICHTE SIEHT ZU. HANDSCHUHE MITBRINGEN.",
              "CINQ ÉTAGES, QUINZE PIÈCES. LES OURS SONT PRÉVENUS. L'HISTOIRE NOUS REGARDE. APPORTER DES GANTS.", "ПЯТЬ ЭТАЖЕЙ, ПЯТНАДЦАТЬ КОМНАТ. МЕДВЕДИ ПРЕДУПРЕЖДЕНЫ. ИСТОРИЯ СМОТРИТ. ВЗЯТЬ ПЕРЧАТКИ.",
              "CINCI ETAJE, CINCISPREZECE CAMERE. URȘII AU FOST ANUNȚAȚI. ISTORIA NE PRIVEȘTE. ADUCEȚI MĂNUȘI."}},

            // --- help ---
            {{"1. Small mixer (or cement truck): 1 cement, 2 sand, 2 gravel, 1 water\n"
              "2. Start the drum, then fill buckets there. A truck pours from its chute\n"
              "3. Mold: drop in rebar, then 2 buckets of concrete\n"
              "4. Jump on it, open the steam, demold\n"
              "5. Haul or crane it into a blue ghost. Molds roll, hang and ride along\n"
              "6. Scoop mortar with a trowel and fling it at the yellow marks\n"
              "Loads that crash into the building knock parts out, mortar or not.\n"
              "Heavy things kill. F1 hides this   F5 respawn   Esc menu",
              "1. Mischmaschine (oder Betonmischer): 1 Zement, 2 Sand, 2 Kies, 1 Wasser\n"
              "2. Trommel starten, dann dort Eimer füllen. Der Betonmischer gießt über die Rutsche\n"
              "3. Schalung: Bewehrung hinein, dann 2 Eimer Beton\n"
              "4. Draufspringen, Dampf aufdrehen, ausschalen\n"
              "5. Mit Muskeln oder Kran in den blauen Umriss setzen. Schalungen rollen und fahren mit\n"
              "6. Mörtel mit der Kelle aufnehmen und auf die gelben Zeichen schleudern\n"
              "Lasten, die ins Gebäude krachen, schlagen Teile heraus, Mörtel hin oder her.\n"
              "Schweres tötet. F1 blendet dies aus   F5 neu starten   Esc Menü",
              "1. Petite bétonnière (ou camion toupie) : 1 ciment, 2 sable, 2 gravier, 1 eau\n"
              "2. La démarrer, puis y remplir des seaux. Le camion coule par sa goulotte\n"
              "3. Moule : ferraillage d'abord, puis 2 seaux de béton\n"
              "4. Sauter dessus, ouvrir la vapeur, démouler\n"
              "5. Porter ou gruter dans un fantôme bleu. Les moules roulent et voyagent aussi\n"
              "6. Prendre du mortier avec une truelle et le lancer sur les marques jaunes\n"
              "Une charge qui percute le bâtiment en arrache des morceaux, mortier ou pas.\n"
              "Le lourd tue. F1 masque ceci   F5 réapparaître   Échap menu",
              "1. Малая мешалка (или бетономешалка): 1 цемент, 2 песка, 2 щебня, 1 вода\n"
              "2. Запусти барабан, потом наполняй вёдра. Бетономешалка льёт через лоток\n"
              "3. Форма: сначала арматура, потом 2 ведра бетона\n"
              "4. Попрыгай сверху, открой пар, сними с формы\n"
              "5. Дотащи или подними краном в синий контур. Формы катаются и ездят на грузовике\n"
              "6. Зачерпни раствор кельмой и метни в жёлтые метки\n"
              "Груз, врезавшийся в здание, выбивает детали, с раствором или без.\n"
              "Тяжёлое убивает. F1 скрыть   F5 возродиться   Esc меню",
              "1. Betoniera mică (sau autobetoniera): 1 ciment, 2 nisip, 2 pietriș, 1 apă\n"
              "2. Pornește toba, apoi umple găleți acolo. Autobetoniera toarnă prin jgheab\n"
              "3. Cofraj: întâi armătura, apoi 2 găleți de beton\n"
              "4. Sari pe el, deschide aburul, decofrează\n"
              "5. Cară-l sau ridică-l cu macaraua în conturul albastru. Cofrajele se rostogolesc\n"
              "6. Ia mortar cu mistria și aruncă-l spre semnele galbene\n"
              "Sarcinile care lovesc clădirea smulg bucăți din ea, cu sau fără mortar.\n"
              "Lucrurile grele ucid. F1 ascunde   F5 reapari   Esc meniu"}},

            // --- menu ---
            {{"Join a yard at:  %s", "Baustelle beitreten:  %s", "Rejoindre un chantier :  %s", "Войти на стройку:  %s", "Intră pe șantierul:  %s"}},
            {{"Your name:  %s", "Dein Name:  %s", "Votre nom :  %s", "Твоё имя:  %s", "Numele tău:  %s"}},
            {{"Settings", "Einstellungen", "Paramètres", "Настройки", "Setări"}},
            {{"Quit", "Beenden", "Quitter", "Выход", "Ieșire"}},
            {{"Nearby: join %s  (%d of %d rats)", "In der Nähe: %s beitreten  (%d von %d Ratten)", "À proximité : rejoindre %s  (%d rats sur %d)", "Рядом: войти к %s  (крыс: %d из %d)", "În apropiere: intră la %s  (%d din %d șobolani)"}},
            {{"Nearby: %s has another version", "In der Nähe: %s hat eine andere Version", "À proximité : %s a une autre version", "Рядом: у %s другая версия", "În apropiere: %s are altă versiune"}},
            {{"Housing for the Soviet Onion. 2 to 4 comrades.", "Wohnungen für die Sowjetzwiebel. 2 bis 4 Genossen.", "Des logements pour l'Oignon soviétique. 2 à 4 camarades.", "Жильё для Советского Лука. От 2 до 4 товарищей.", "Locuințe pentru Ceapa Sovietică. 2 până la 4 tovarăși."}},

            // --- pause ---
            {{"TEA BREAK", "TEEPAUSE", "PAUSE THÉ", "ПЕРЕРЫВ НА ЧАЙ", "PAUZĂ DE CEAI"}},
            {{"(the others keep working)", "(die anderen arbeiten weiter)", "(les autres continuent de travailler)", "(остальные работают дальше)", "(ceilalți muncesc mai departe)"}},
            {{"(the work goes on without you)", "(die Arbeit geht ohne dich weiter)", "(le travail continue sans vous)", "(работа идёт без тебя)", "(munca merge înainte fără tine)"}},
            {{"Back to work", "Zurück an die Arbeit", "Retour au travail", "За работу", "Înapoi la muncă"}},
            {{"Back to the bureau", "Zurück ins Büro", "Retour au bureau", "Назад в бюро", "Înapoi la birou"}},
            {{"Give up this contract: back to the bureau", "Auftrag aufgeben: zurück ins Büro", "Abandonner ce contrat : retour au bureau", "Бросить заказ: назад в бюро", "Renunță la contract: înapoi la birou"}},
            {{"Copy internet address:  %s", "Internetadresse kopieren:  %s", "Copier l'adresse internet :  %s", "Копировать адрес в интернете:  %s", "Copiază adresa de internet:  %s"}},
            {{"Copy same-network address:  %s", "Netzwerkadresse kopieren:  %s", "Copier l'adresse du réseau local :  %s", "Копировать адрес в локальной сети:  %s", "Copiază adresa din rețeaua locală:  %s"}},
            {{"Leave the yard", "Baustelle verlassen", "Quitter le chantier", "Покинуть стройку", "Părăsește șantierul"}},
            {{"Copied. Friends paste it into the join row of the menu with Ctrl+V.", "Kopiert. Freunde fügen sie im Menü beim Beitreten mit Strg+V ein.", "Copié. Vos amis le collent dans la ligne « Rejoindre » du menu avec Ctrl+V.", "Скопировано. Друзья вставляют его в меню в строку входа: Ctrl+V.", "Copiat. Prietenii îl lipesc în meniu, la rândul de intrare, cu Ctrl+V."}},
            {{"Could not copy it.", "Kopieren fehlgeschlagen.", "La copie a échoué.", "Не удалось скопировать.", "Nu s-a putut copia."}},
            {{"Esc: how friends join", "Esc: So kommen Freunde dazu", "Échap : inviter des amis", "Esc: как позвать друзей", "Esc: cum intră prietenii"}},
            {{"this computer", "diesen Computer", "cet ordinateur", "этот компьютер", "acest calculator"}},
            {{"Forward UDP port %d to %s in the router, or share a virtual LAN.", "Leite im Router den UDP-Port %d an %s weiter oder nutzt ein gemeinsames virtuelles LAN.", "Redirigez le port UDP %d vers %s dans la box, ou partagez un réseau local virtuel.", "Пробрось UDP-порт %d на %s в роутере или используйте общую виртуальную сеть.", "Redirecționează portul UDP %d către %s în router sau folosiți un LAN virtual comun."}},
            {{"The router was not asked.", "Der Router wurde nicht gefragt.", "La box n'a pas été sollicitée.", "Роутер не опрашивался.", "Routerul nu a fost întrebat."}},
            {{"Asking the router to let friends in...", "Router wird gebeten, Freunde hereinzulassen...", "Demande à la box de laisser entrer vos amis...", "Просим роутер впустить друзей...", "Rugăm routerul să lase prietenii să intre..."}},
            {{"No router offered to open the port (UPnP may be off).", "Kein Router wollte den Port öffnen (UPnP ist vielleicht aus).", "Aucune box n'a proposé d'ouvrir le port (UPnP est peut-être désactivé).", "Ни один роутер не готов открыть порт (возможно, UPnP выключен).", "Niciun router nu a oferit să deschidă portul (poate UPnP e oprit)."}},
            {{"The router refused to open the port.", "Der Router hat sich geweigert, den Port zu öffnen.", "La box a refusé d'ouvrir le port.", "Роутер отказался открыть порт.", "Routerul a refuzat să deschidă portul."}},
            {{"The router lets friends in. Send them the internet address.", "Der Router lässt Freunde herein. Schick ihnen die Internetadresse.", "La box laisse entrer vos amis. Envoyez-leur l'adresse internet.", "Роутер впускает друзей. Отправь им адрес в интернете.", "Routerul lasă prietenii să intre. Trimite-le adresa de internet."}},
            {{"Your provider shares one internet address among customers: friends cannot reach you directly. Share a virtual LAN.", "Dein Anbieter teilt eine Internetadresse unter Kunden auf: Freunde erreichen dich nicht direkt. Nutzt ein gemeinsames virtuelles LAN.",
              "Votre fournisseur partage une adresse internet entre ses clients : vos amis ne peuvent pas vous joindre directement. Partagez un réseau local virtuel.", "Провайдер делит один адрес между клиентами: друзья не могут подключиться напрямую. Используйте общую виртуальную сеть.",
              "Furnizorul tău împarte o adresă de internet între clienți: prietenii nu pot ajunge direct la tine. Folosiți un LAN virtual comun."}},
            {{"The router opened UDP port %d but did not tell your internet address. Look it up and send it to friends.", "Der Router hat den UDP-Port %d geöffnet, aber deine Internetadresse nicht verraten. Schlag sie nach und schick sie deinen Freunden.",
              "La box a ouvert le port UDP %d mais n'a pas indiqué votre adresse internet. Cherchez-la et envoyez-la à vos amis.", "Роутер открыл UDP-порт %d, но не сообщил твой адрес в интернете. Узнай его и отправь друзьям.",
              "Routerul a deschis portul UDP %d, dar nu a spus adresa ta de internet. Caut-o și trimite-o prietenilor."}},

            // --- connecting ---
            {{"Lost the host. Knocking again...", "Host verloren. Klopfe erneut an...", "Hôte perdu. On frappe à nouveau...", "Связь с хостом потеряна. Стучим снова...", "Gazda s-a pierdut. Batem din nou..."}},
            {{"Knocking on the gate...", "Klopfe ans Tor...", "On frappe au portail...", "Стучим в ворота...", "Batem la poartă..."}},
            {{"could not open the port: is another yard already running?", "Port lässt sich nicht öffnen: Läuft schon eine andere Baustelle?", "impossible d'ouvrir le port : un autre chantier est-il déjà ouvert ?", "не удалось открыть порт: может, уже запущена другая стройка?", "portul nu s-a putut deschide: rulează deja alt șantier?"}},
            {{"different game version", "andere Spielversion", "version du jeu différente", "другая версия игры", "altă versiune a jocului"}},
            {{"the yard is full (4 rats)", "die Baustelle ist voll (4 Ratten)", "le chantier est complet (4 rats)", "стройка заполнена (4 крысы)", "șantierul e plin (4 șobolani)"}},
            {{"unknown address", "unbekannte Adresse", "adresse inconnue", "неизвестный адрес", "adresă necunoscută"}},
            {{"could not open a socket", "Netzwerkverbindung lässt sich nicht öffnen", "impossible d'ouvrir une connexion réseau", "не удалось открыть сетевое соединение", "nu s-a putut deschide o conexiune de rețea"}},
            {{"the host closed the yard", "der Host hat die Baustelle geschlossen", "l'hôte a fermé le chantier", "хост закрыл стройку", "gazda a închis șantierul"}},
            {{"connection lost", "Verbindung verloren", "connexion perdue", "соединение потеряно", "conexiune pierdută"}},
            {{"nobody answered: is the address right and the host's port open?", "keine Antwort: Stimmt die Adresse, ist der Port des Hosts offen?", "pas de réponse : l'adresse est-elle bonne et le port de l'hôte ouvert ?", "никто не ответил: верен ли адрес и открыт ли порт хоста?", "niciun răspuns: adresa e corectă și portul gazdei e deschis?"}},

            // --- settings ---
            {{"SETTINGS", "EINSTELLUNGEN", "PARAMÈTRES", "НАСТРОЙКИ", "SETĂRI"}},
            {{"Sound", "Ton", "Son", "Звук", "Sunet"}},
            {{"SOUND", "TON", "SON", "ЗВУК", "SUNET"}},
            {{"volume of engines, machines, surroundings...", "Lautstärke von Motoren, Maschinen, Umgebung...", "volume des moteurs, machines, environnement...", "громкость моторов, машин, окружения...", "volumul motoarelor, utilajelor, mediului..."}},
            {{"Language", "Sprache", "Langue", "Язык", "Limbă"}},
            {{"LANGUAGE", "SPRACHE", "LANGUE", "ЯЗЫК", "LIMBĂ"}},
            {{"Mouse speed", "Mausgeschwindigkeit", "Vitesse de la souris", "Скорость мыши", "Viteza mouse-ului"}},
            {{"Invert up and down", "Hoch und runter umkehren", "Inverser haut et bas", "Инверсия по вертикали", "Inversează sus și jos"}},
            {{"Full screen", "Vollbild", "Plein écran", "Полный экран", "Ecran complet"}},
            {{"on", "an", "oui", "вкл", "pornit"}},
            {{"off", "aus", "non", "выкл", "oprit"}},
            {{"Back", "Zurück", "Retour", "Назад", "Înapoi"}},
            {{"Everything", "Alles", "Tout", "Всё", "Totul"}},
            {{"Engines", "Motoren", "Moteurs", "Моторы", "Motoare"}},
            {{"motors, tyres, tracks, brakes", "Motoren, Reifen, Ketten, Bremsen", "moteurs, pneus, chenilles, freins", "двигатели, шины, гусеницы, тормоза", "motoare, anvelope, șenile, frâne"}},
            {{"Machines", "Maschinen", "Machines", "Механизмы", "Utilaje"}},
            {{"drum, hydraulics, steam, digging", "Trommel, Hydraulik, Dampf, Graben", "toupie, hydraulique, vapeur, creusement", "барабан, гидравлика, пар, копание", "tobă, hidraulică, abur, săpat"}},
            {{"Signals", "Signale", "Signaux", "Сигналы", "Semnale"}},
            {{"horn, reversing beep, bell, fanfare", "Hupe, Rückfahrpiepser, Glocke, Fanfare", "klaxon, bip de recul, cloche, fanfare", "гудок, сигнал заднего хода, звонок, фанфары", "claxon, semnal de mers înapoi, clopoțel, fanfară"}},
            {{"Rats and things", "Ratten und Dinge", "Rats et objets", "Крысы и предметы", "Șobolani și obiecte"}},
            {{"jumps, thuds, pouring, squeaks", "Sprünge, Aufprall, Gießen, Quieken", "sauts, chocs, coulage, couinements", "прыжки, удары, заливка, писк", "sărituri, lovituri, turnare, chițăit"}},
            {{"Surroundings", "Umgebung", "Environnement", "Окружение", "Mediu"}},
            {{"wind and birds", "Wind und Vögel", "vent et oiseaux", "ветер и птицы", "vânt și păsări"}},
            {{"Up/Down choose   Left/Right change   or use the mouse   Esc back", "Hoch/Runter wählen   Links/Rechts ändern   oder mit der Maus   Esc zurück", "Haut/Bas choisir   Gauche/Droite modifier   ou à la souris   Échap retour", "Вверх/Вниз выбор   Влево/Вправо изменить   или мышью   Esc назад", "Sus/Jos alege   Stânga/Dreapta schimbă   sau cu mouse-ul   Esc înapoi"}},
        };
        return list;
    }

    const std::vector<Counted>& counted_texts() {
        static const std::vector<Counted> list = {
            {"%d wall", "%d walls", {{"%d wall", "%d walls", "%d walls"}, {"%d Wand", "%d Wände", "%d Wände"}, {"%d mur", "%d murs", "%d murs"}, {"%d стена", "%d стены", "%d стен"}, {"%d perete", "%d pereți", "%d de pereți"}}},
            {"%d window", "%d windows", {{"%d window", "%d windows", "%d windows"}, {"%d Fenster", "%d Fenster", "%d Fenster"}, {"%d fenêtre", "%d fenêtres", "%d fenêtres"}, {"%d окно", "%d окна", "%d окон"}, {"%d fereastră", "%d ferestre", "%d de ferestre"}}},
            {"%d door", "%d doors", {{"%d door", "%d doors", "%d doors"}, {"%d Tür", "%d Türen", "%d Türen"}, {"%d porte", "%d portes", "%d portes"}, {"%d дверь", "%d двери", "%d дверей"}, {"%d ușă", "%d uși", "%d de uși"}}},
            {"%d slab", "%d slabs", {{"%d slab", "%d slabs", "%d slabs"}, {"%d Decke", "%d Decken", "%d Decken"}, {"%d dalle", "%d dalles", "%d dalles"}, {"%d плита", "%d плиты", "%d плит"}, {"%d placă", "%d plăci", "%d de plăci"}}},
            {"%d flight of stairs", "%d flights of stairs", {{"%d flight of stairs", "%d flights of stairs", "%d flights of stairs"}, {"%d Treppe", "%d Treppen", "%d Treppen"}, {"%d escalier", "%d escaliers", "%d escaliers"}, {"%d лестница", "%d лестницы", "%d лестниц"}, {"%d scară", "%d scări", "%d de scări"}}},
            {"%d stairwell", "%d stairwells", {{"%d stairwell", "%d stairwells", "%d stairwells"}, {"%d Treppenauge", "%d Treppenaugen", "%d Treppenaugen"}, {"%d trémie", "%d trémies", "%d trémies"}, {"%d плита с проёмом", "%d плиты с проёмом", "%d плит с проёмом"}, {"%d placă cu gol", "%d plăci cu gol", "%d de plăci cu gol"}}},
            {"%d floor", "%d floors", {{"%d floor", "%d floors", "%d floors"}, {"%d Stockwerk", "%d Stockwerke", "%d Stockwerke"}, {"%d étage", "%d étages", "%d étages"}, {"%d этаж", "%d этажа", "%d этажей"}, {"%d etaj", "%d etaje", "%d de etaje"}}},
            {"%d panel", "%d panels", {{"%d panel", "%d panels", "%d panels"}, {"%d Platte", "%d Platten", "%d Platten"}, {"%d panneau", "%d panneaux", "%d panneaux"}, {"%d панель", "%d панели", "%d панелей"}, {"%d panou", "%d panouri", "%d de panouri"}}},
            {"%d lamp", "%d lamps", {{"%d lamp", "%d lamps", "%d lamps"}, {"%d Lampe", "%d Lampen", "%d Lampen"}, {"%d lampe", "%d lampes", "%d lampes"}, {"%d лампа", "%d лампы", "%d ламп"}, {"%d lampă", "%d lămpi", "%d de lămpi"}}},
            {"%d dollop", "%d dollops", {{"%d dollop", "%d dollops", "%d dollops"}, {"%d Batzen", "%d Batzen", "%d Batzen"}, {"%d dose", "%d doses", "%d doses"}, {"%d порция", "%d порции", "%d порций"}, {"%d porție", "%d porții", "%d de porții"}}},
            {"%d bucket", "%d buckets", {{"%d bucket", "%d buckets", "%d buckets"}, {"%d Eimer", "%d Eimer", "%d Eimer"}, {"%d seau", "%d seaux", "%d seaux"}, {"%d ведро", "%d ведра", "%d вёдер"}, {"%d găleată", "%d găleți", "%d de găleți"}}},
            {"%d mold", "%d molds", {{"%d mold", "%d molds", "%d molds"}, {"%d Schalung", "%d Schalungen", "%d Schalungen"}, {"%d moule", "%d moules", "%d moules"}, {"%d форма", "%d формы", "%d форм"}, {"%d cofraj", "%d cofraje", "%d de cofraje"}}},
            {"%d minute", "%d minutes", {{"%d minute", "%d minutes", "%d minutes"}, {"%d Minute", "%d Minuten", "%d Minuten"}, {"%d minute", "%d minutes", "%d minutes"}, {"%d минуту", "%d минуты", "%d минут"}, {"%d minut", "%d minute", "%d de minute"}}},
            {"%d rat", "%d rats", {{"%d rat", "%d rats", "%d rats"}, {"%d Ratte", "%d Ratten", "%d Ratten"}, {"%d rat", "%d rats", "%d rats"}, {"%d крыса", "%d крысы", "%d крыс"}, {"%d șobolan", "%d șobolani", "%d de șobolani"}}},
            {"%d machine of our own", "%d machines of our own", {{"%d machine of our own", "%d machines of our own", "%d machines of our own"}, {"%d eigene Maschine", "%d eigene Maschinen", "%d eigene Maschinen"}, {"%d engin à nous", "%d engins à nous", "%d engins à nous"}, {"%d своя машина", "%d своих машины", "%d своих машин"}, {"%d utilaj al nostru", "%d utilaje ale noastre", "%d de utilaje ale noastre"}}},
            {"%d machine for sale", "%d machines for sale", {{"%d machine for sale", "%d machines for sale", "%d machines for sale"}, {"%d Maschine zu verkaufen", "%d Maschinen zu verkaufen", "%d Maschinen zu verkaufen"}, {"%d engin à vendre", "%d engins à vendre", "%d engins à vendre"}, {"%d машина в продаже", "%d машины в продаже", "%d машин в продаже"}, {"%d utilaj de vânzare", "%d utilaje de vânzare", "%d de utilaje de vânzare"}}},
            {"%d special order", "%d special orders", {{"%d special order", "%d special orders", "%d special orders"}, {"%d Sonderauftrag", "%d Sonderaufträge", "%d Sonderaufträge"}, {"%d commande spéciale", "%d commandes spéciales", "%d commandes spéciales"}, {"%d спецзаказ", "%d спецзаказа", "%d спецзаказов"}, {"%d comandă specială", "%d comenzi speciale", "%d de comenzi speciale"}}},
            // onion money: bulb and rouble run together in every language
            {"%d bulble", "%d bulbles", {{"%d bulble", "%d bulbles", "%d bulbles"}, {"%d Zwubel", "%d Zwubel", "%d Zwubel"}, {"%d oignouble", "%d oignoubles", "%d oignoubles"}, {"%d лубль", "%d лубля", "%d лублей"}, {"%d ceprublă", "%d cepruble", "%d de cepruble"}}},
        };
        return list;
    }

    void set_language(Lang l) { g_language = l; }
    Lang language() { return g_language; }

    const char* language_code(Lang l) {
        static const char* const codes[] = {"en", "de", "fr", "ru", "ro"};
        return codes[int(l)];
    }
    const char* language_name(Lang l) {
        static const char* const names[] = {"English", "Deutsch", "Français", "Русский", "Română"};
        return names[int(l)];
    }
    bool language_from(const std::string& code, Lang* out) {
        for (int i = 0; i < int(Lang::Count); i++)
            if (code == language_code(Lang(i))) { *out = Lang(i); return true; }
        return false;
    }

    const char* tr(const char* english) {
        static const std::unordered_map<std::string_view, const Text*> index = [] {
            std::unordered_map<std::string_view, const Text*> m;
            for (const Text& t : texts()) m.emplace(t.in[0], &t);
            return m;
        }();
        if (g_language == Lang::English) return english;
        const auto it = index.find(english);
        return it == index.end() ? english : it->second->in[int(g_language)];
    }

    std::string trn(int n, const char* one, const char* many) {
        int form = n == 1 ? 0 : 2;
        const int ten = n % 10, hundred = n % 100;
        switch (g_language) {
            case Lang::French: form = n <= 1 ? 0 : 2; break;
            case Lang::Russian: form = ten == 1 && hundred != 11 ? 0 : ten >= 2 && ten <= 4 && (hundred < 12 || hundred > 14) ? 1 : 2; break;
            case Lang::Romanian: form = n == 1 ? 0 : n == 0 || (hundred >= 1 && hundred <= 19) ? 1 : 2; break;
            default: break;
        }
        const char* text = n == 1 ? one : many;
        for (const Counted& c : counted_texts())
            if (std::string_view(c.one) == one) text = c.in[int(g_language)][form];
        char out[96];
        std::snprintf(out, sizeof(out), text, n);
        return out;
    }
}
