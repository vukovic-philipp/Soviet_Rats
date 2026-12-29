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
            {{"smoke a %s", "eine %s rauchen", "fumer une %s", "закурить «%s»", "fumează o %s"}},
            {{"fill the bucket with water", "Eimer mit Wasser füllen", "remplir le seau d'eau", "набрать воды в ведро", "umple găleata cu apă"}},
            {{"start the drum", "Trommel starten", "démarrer la toupie", "запустить барабан", "pornește toba"}},
            {{"fill the bucket with concrete", "Eimer mit Beton füllen", "remplir le seau de béton", "набрать бетона в ведро", "umple găleata cu beton"}},
            {{"change mold (now: %s)", "Schalung wechseln (jetzt: %s)", "changer de moule (actuel : %s)", "сменить форму (сейчас: %s)", "schimbă cofrajul (acum: %s)"}},
            {{"demold the %s", "%s ausschalen", "démouler : %s", "снять с формы: %s", "decofrează: %s"}},
            {{"hold to open the steam valve", "halten: Dampfventil öffnen", "maintenir : ouvrir la vanne de vapeur", "удерживай: открыть паровой вентиль", "ține apăsat: deschide robinetul de abur"}},
            {{"mortar the panel", "Platte vermörteln", "fixer le panneau au mortier", "закрепить панель раствором", "fixează panoul cu mortar"}},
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
            {{"3 GIANT", "3 RIESIG", "3 GÉANT", "3 ГИГАНТЫ", "3 URIAȘE"}},
            {{"HOLIDAY", "FEIERTAG", "JOUR FÉRIÉ", "ПРАЗДНИК", "SĂRBĂTOARE"}},
            {{"small", "klein", "petit", "малая", "mică"}},
            {{"medium", "mittel", "moyen", "средняя", "medie"}},
            {{"giant", "riesig", "géant", "гигантская", "uriașă"}},
            {{"holiday", "Feiertag", "jour férié", "праздничная", "sărbătoare"}},
            {{"Place", "Ort", "Lieu", "Место", "Loc"}},
            {{"Building", "Gebäude", "Bâtiment", "Здание", "Clădire"}},
            {{"Pay", "Lohn", "Paie", "Оплата", "Plată"}},
            {{"Supplied", "Gestellt", "Fourni", "Выдаётся", "Dotare"}},
            {{"Panels", "Platten", "Panneaux", "Панели", "Panouri"}},
            {{"Concrete", "Beton", "Béton", "Бетон", "Beton"}},
            {{"Deadline", "Frist", "Délai", "Срок", "Termen"}},
            {{"Quality", "Qualität", "Qualité", "Качество", "Calitate"}},
            {{"%s in %s", "%s in %s", "%s en %s", "%s за %s", "%s în %s"}},
            {{"none, but no deadline either", "keiner, aber auch keine Frist", "aucune, mais pas de délai non plus", "нет, но и срока нет", "niciuna, dar nici termen"}},
            {{"MINISTRY OF HOUSING OF THE SOVIET ONION", "WOHNUNGSBAUMINISTERIUM DER SOWJETZWIEBEL", "MINISTÈRE DU LOGEMENT DE L'OIGNON SOVIÉTIQUE", "МИНИСТЕРСТВО ЖИЛЬЯ СОВЕТСКОГО ЛУКА", "MINISTERUL LOCUINȚELOR AL CEPEI SOVIETICE"}},
            {{"CONTRACT No. %d   -   category: %s", "AUFTRAG Nr. %d   -   Kategorie: %s", "CONTRAT N° %d   -   catégorie : %s", "ДОГОВОР № %d   -   категория: %s", "CONTRACT Nr. %d   -   categorie: %s"}},
            {{"%s minutes", "%s Minuten", "%s minutes", "%s минут", "%s minute"}},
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
            {{"The Bureau", "Das Büro", "Le bureau", "Бюро", "Biroul"}},

            // --- the computer: machines and packing ---
            {{"What will it be, comrade?", "Was darf es sein, Genosse?", "Que désirez-vous, camarade ?", "Чего желаете, товарищ?", "Ce dorești, tovarășe?"}},
            {{"CONTRACTS", "AUFTRÄGE", "CONTRATS", "ЗАКАЗЫ", "CONTRACTE"}},
            {{"MOTOR POOL", "FUHRPARK", "PARC AUTOMOBILE", "АВТОПАРК", "PARC AUTO"}},
            {{"MOTOR SHOP", "FAHRZEUGHANDEL", "MAGASIN D'ENGINS", "МАГАЗИН ТЕХНИКИ", "MAGAZIN DE UTILAJE"}},
            {{"%d of %d finished", "%d von %d erledigt", "%d sur %d terminés", "выполнено %d из %d", "%d din %d terminate"}},
            {{"W/S choose   [E] open   [RMB] stand up", "W/S wählen   [E] öffnen   [RMT] aufstehen", "W/S choisir   [E] ouvrir   [clic d.] se lever", "W/S выбор   [E] открыть   [ПКМ] встать", "W/S alege   [E] deschide   [clic dr.] ridică-te"}},
            {{"W/S contract   A/D category   [E] take the paper   [RMB] back", "W/S Auftrag   A/D Kategorie   [E] Papier nehmen   [RMT] zurück", "W/S contrat   A/D catégorie   [E] prendre le papier   [clic d.] retour", "W/S заказ   A/D категория   [E] взять бумагу   [ПКМ] назад", "W/S contract   A/D categorie   [E] ia hârtia   [clic dr.] înapoi"}},
            {{"W/S choose   [E] buy   [RMB] back", "W/S wählen   [E] kaufen   [RMT] zurück", "W/S choisir   [E] acheter   [clic d.] retour", "W/S выбор   [E] купить   [ПКМ] назад", "W/S alege   [E] cumpără   [clic dr.] înapoi"}},
            {{"W/S choose   [RMB] back", "W/S wählen   [RMT] zurück", "W/S choisir   [clic d.] retour", "W/S выбор   [ПКМ] назад", "W/S alege   [clic dr.] înapoi"}},
            {{"W/S choose   A/D change   [E] done   [RMB] back", "W/S wählen   A/D ändern   [E] fertig   [RMT] zurück", "W/S choisir   A/D modifier   [E] terminé   [clic d.] retour", "W/S выбор   A/D изменить   [E] готово   [ПКМ] назад", "W/S alege   A/D schimbă   [E] gata   [clic dr.] înapoi"}},
            {{"W/S choose   [E] sign   [RMB] back", "W/S wählen   [E] unterschreiben   [RMT] zurück", "W/S choisir   [E] signer   [clic d.] retour", "W/S выбор   [E] подписать   [ПКМ] назад", "W/S alege   [E] semnează   [clic dr.] înapoi"}},
            {{"W/S choose   [E] pick the machines   [RMB] back", "W/S wählen   [E] Maschinen auswählen   [RMT] zurück", "W/S choisir   [E] choisir les engins   [clic d.] retour", "W/S выбор   [E] выбрать технику   [ПКМ] назад", "W/S alege   [E] alege utilajele   [clic dr.] înapoi"}},
            {{"W/S choose   [E] take along or leave   [RMB] done", "W/S wählen   [E] mitnehmen oder dalassen   [RMT] fertig", "W/S choisir   [E] emmener ou laisser   [clic d.] terminé", "W/S выбор   [E] взять или оставить   [ПКМ] готово", "W/S alege   [E] ia sau lasă acasă   [clic dr.] gata"}},
            {{"MACHINES FOR THE CONTRACT", "MASCHINEN FÜR DEN AUFTRAG", "ENGINS POUR LE CONTRAT", "ТЕХНИКА ДЛЯ ЗАКАЗА", "UTILAJE PENTRU CONTRACT"}},
            {{"SIGN THE CONTRACT", "AUFTRAG UNTERSCHREIBEN", "SIGNER LE CONTRAT", "ПОДПИСАТЬ ЗАКАЗ", "SEMNEAZĂ CONTRACTUL"}},
            {{"machines", "Maschinen", "engins", "техника", "utilaje"}},
            {{"Only one of each kind: a tick here leaves the other one at home.", "Von jeder Art nur eine: Ein Haken hier lässt die andere zu Hause.", "Un seul de chaque type : cocher celui-ci laisse l'autre au dépôt.", "Только одна машина каждого вида: отметка здесь оставит другую дома.", "Doar unul de fiecare fel: bifa aici îl lasă pe celălalt acasă."}},
            {{"Always comes along: nothing gets built without it.", "Kommt immer mit: Ohne ihn wird nichts gebaut.", "Vient toujours : sans lui, rien ne se construit.", "Едет всегда: без неё ничего не построить.", "Vine mereu: fără ea nu se construiește nimic."}},
            {{"[E] pack for it    [RMB] put it back", "[E] dafür packen    [RMT] zurücklegen", "[E] préparer le matériel    [clic d.] reposer", "[E] собрать технику    [ПКМ] положить назад", "[E] pregătește utilajele    [clic dr.] pune înapoi"}},
            {{"room for %s, hope", "Platz für %s, Hoffnung", "place pour %s, de l'espoir", "место под: %s, надежда", "loc pentru %s, speranță"}},
            {{"%d km/h", "%d km/h", "%d km/h", "%d км/ч", "%d km/h"}},
            {{"boom %d m, hook %d cm/s", "Ausleger %d m, Haken %d cm/s", "flèche %d m, crochet %d cm/s", "стрела %d м, крюк %d см/с", "braț %d m, cârlig %d cm/s"}},
            {{"drum: %d ingredients, mixes in %d s", "Trommel: %d Zutaten, mischt in %d s", "cuve : %d ingrédients, mélange en %d s", "барабан: %d порций, мешает за %d с", "tambur: %d ingrediente, amestecă în %d s"}},
            {{"bucket: %d sacks", "Schaufel: %d Säcke", "godet : %d sacs", "ковш: %d мешков", "cupă: %d saci"}},
            {{"Sold out. You own everything with wheels.", "Ausverkauft. Euch gehört alles, was Räder hat.", "Épuisé. Tout ce qui roule est à vous.", "Распродано. Всё, что на колёсах, уже ваше.", "Epuizat. Tot ce are roți este al vostru."}},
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
            {{"wide mold", "breite Schalung", "moule large", "широкая форма", "cofraj lat"}},
            {{"Onion Depot No. 3", "Zwiebellager Nr. 3", "Dépôt d'oignons n° 3", "Луковый склад № 3", "Depozitul de ceapă nr. 3"}},
            {{"ONIONS PREFER THE DARK STOP NO WINDOWS STOP WALLS MAY BE CAST IN ONE PIECE STOP BRING THE WIDE MOLD STOP", "ZWIEBELN MÖGEN ES DUNKEL STOP KEINE FENSTER STOP WÄNDE DÜRFEN AUS EINEM STÜCK SEIN STOP BREITE SCHALUNG MITBRINGEN STOP", "LES OIGNONS PRÉFÈRENT LE NOIR STOP PAS DE FENÊTRES STOP MURS D'UN SEUL BLOC AUTORISÉS STOP APPORTEZ LE MOULE LARGE STOP", "ЛУК ЛЮБИТ ТЕМНОТУ ТЧК БЕЗ ОКОН ТЧК СТЕНЫ МОЖНО ОТЛИТЬ ОДНИМ КУСКОМ ТЧК ВОЗЬМИТЕ ШИРОКУЮ ФОРМУ ТЧК", "CEAPA PREFERĂ ÎNTUNERICUL STOP FĂRĂ FERESTRE STOP PEREȚII POT FI TURNAȚI DINTR-O BUCATĂ STOP ADUCEȚI COFRAJUL LAT STOP"}},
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
            {{"TRAM WAS CANCELLED STOP SHELTER WAS NOT STOP LEAVE THE FRONT OPEN STOP", "STRASSENBAHN WURDE GESTRICHEN STOP UNTERSTAND NICHT STOP VORNE OFFEN LASSEN STOP", "TRAMWAY ANNULÉ STOP ABRI MAINTENU STOP LAISSER LA FAÇADE OUVERTE STOP", "ТРАМВАЙ ОТМЕНЁН ТЧК НАВЕС НЕ ОТМЕНЁН ТЧК ПЕРЕД ОСТАВИТЬ ОТКРЫТЫМ ТЧК", "TRAMVAIUL A FOST ANULAT STOP ADĂPOSTUL NU STOP LĂSAȚI FAȚA DESCHISĂ STOP"}},
            {{"Onion Kiosk", "Zwiebelkiosk", "Kiosque à oignons", "Луковый киоск", "Chioșc de ceapă"}},
            {{"CITIZENS QUEUE WITHOUT KNOWING FOR WHAT STOP GIVE THEM A KIOSK STOP", "BÜRGER STEHEN SCHLANGE UND WISSEN NICHT WOFÜR STOP GEBT IHNEN EINEN KIOSK STOP", "LES CITOYENS FONT LA QUEUE SANS SAVOIR POURQUOI STOP DONNEZ-LEUR UN KIOSQUE STOP", "ГРАЖДАНЕ СТОЯТ В ОЧЕРЕДИ НЕ ЗНАЯ ЗА ЧЕМ ТЧК ДАЙТЕ ИМ КИОСК ТЧК", "CETĂȚENII STAU LA COADĂ FĂRĂ SĂ ȘTIE LA CE STOP DAȚI-LE UN CHIOȘC STOP"}},
            {{"Watchman's Lodge", "Wächterhäuschen", "Loge du gardien", "Сторожка", "Cabina paznicului"}},
            {{"WATCHMAN HAS NOTHING TO WATCH STOP BUILD LODGE THEN HE WATCHES LODGE STOP", "WÄCHTER HAT NICHTS ZU BEWACHEN STOP HÄUSCHEN BAUEN DANN BEWACHT ER DAS HÄUSCHEN STOP", "LE GARDIEN N'A RIEN À GARDER STOP CONSTRUIRE UNE LOGE ET IL GARDERA LA LOGE STOP", "СТОРОЖУ НЕЧЕГО СТОРОЖИТЬ ТЧК ПОСТРОИТЬ СТОРОЖКУ БУДЕТ СТОРОЖИТЬ ЕЁ ТЧК", "PAZNICUL NU ARE CE PĂZI STOP CONSTRUIȚI CABINA ȘI VA PĂZI CABINA STOP"}},
            {{"Tool Shed", "Geräteschuppen", "Remise à outils", "Сарай для инструмента", "Magazie de scule"}},
            {{"TOOLS MISSING SINCE SPRING STOP SHED WILL ATTRACT THEM STOP NO WINDOWS STOP", "WERKZEUG SEIT FRÜHLING VERSCHWUNDEN STOP SCHUPPEN WIRD ES ANLOCKEN STOP KEINE FENSTER STOP", "OUTILS DISPARUS DEPUIS LE PRINTEMPS STOP LA REMISE LES ATTIRERA STOP PAS DE FENÊTRES STOP", "ИНСТРУМЕНТ ПРОПАЛ ЕЩЁ ВЕСНОЙ ТЧК САРАЙ ЕГО ПРИМАНИТ ТЧК БЕЗ ОКОН ТЧК", "SCULELE LIPSESC DIN PRIMĂVARĂ STOP MAGAZIA LE VA ATRAGE STOP FĂRĂ FERESTRE STOP"}},
            {{"Village Post Office", "Dorfpostamt", "Bureau de poste du village", "Сельская почта", "Poșta din sat"}},
            {{"ALL LETTERS ARRIVE HERE STOP NONE LEAVE STOP BUILD ACCORDINGLY STOP", "ALLE BRIEFE KOMMEN HIER AN STOP KEINER GEHT WEITER STOP ENTSPRECHEND BAUEN STOP", "TOUTES LES LETTRES ARRIVENT ICI STOP AUCUNE NE REPART STOP CONSTRUIRE EN CONSÉQUENCE STOP", "ВСЕ ПИСЬМА ПРИХОДЯТ СЮДА ТЧК НИ ОДНО НЕ УХОДИТ ТЧК СТРОИТЬ СООТВЕТСТВЕННО ТЧК", "TOATE SCRISORILE AJUNG AICI STOP NICIUNA NU PLEACĂ STOP CONSTRUIȚI CA ATARE STOP"}},
            {{"Market Stall of Plenty", "Marktstand des Überflusses", "Étal de l'abondance", "Прилавок изобилия", "Taraba belșugului"}},
            {{"PLENTY EXPECTED ANY DAY STOP STALL MUST BE READY STOP FRONT STAYS OPEN STOP", "ÜBERFLUSS WIRD TÄGLICH ERWARTET STOP STAND MUSS FERTIG SEIN STOP VORNE BLEIBT OFFEN STOP", "ABONDANCE ATTENDUE D'UN JOUR À L'AUTRE STOP L'ÉTAL DOIT ÊTRE PRÊT STOP FAÇADE OUVERTE STOP", "ИЗОБИЛИЕ ОЖИДАЕТСЯ СО ДНЯ НА ДЕНЬ ТЧК ПРИЛАВОК ДОЛЖЕН БЫТЬ ГОТОВ ТЧК ПЕРЕД ОТКРЫТ ТЧК", "BELȘUGUL E AȘTEPTAT ZILNIC STOP TARABA TREBUIE SĂ FIE GATA STOP FAȚA RĂMÂNE DESCHISĂ STOP"}},
            {{"First Aid Post", "Sanitätsposten", "Poste de secours", "Медпункт", "Punct de prim ajutor"}},
            {{"RATS KEEP FALLING OFF THINGS STOP BUILD FIRST AID POST STOP DO NOT FALL OFF IT STOP", "RATTEN FALLEN STÄNDIG IRGENDWO HERUNTER STOP SANITÄTSPOSTEN BAUEN STOP NICHT HERUNTERFALLEN STOP", "LES RATS N'ARRÊTENT PAS DE TOMBER STOP CONSTRUIRE POSTE DE SECOURS STOP NE PAS EN TOMBER STOP", "КРЫСЫ ПОСТОЯННО ОТКУДА-ТО ПАДАЮТ ТЧК ПОСТРОИТЬ МЕДПУНКТ ТЧК С НЕГО НЕ ПАДАТЬ ТЧК", "ȘOBOLANII CAD MEREU DE PE CÂTE CEVA STOP CONSTRUIȚI PUNCT DE PRIM AJUTOR STOP NU CĂDEȚI DE PE EL STOP"}},
            {{"Beekeeper's Cabin", "Imkerhütte", "Cabane de l'apiculteur", "Домик пасечника", "Cabana apicultorului"}},
            {{"BEES HAVE HOUSING STOP BEEKEEPER DOES NOT STOP CORRECT THIS STOP", "BIENEN HABEN WOHNRAUM STOP IMKER NICHT STOP BITTE BERICHTIGEN STOP", "LES ABEILLES SONT LOGÉES STOP L'APICULTEUR NON STOP CORRIGER CELA STOP", "У ПЧЁЛ ЖИЛЬЁ ЕСТЬ ТЧК У ПАСЕЧНИКА НЕТ ТЧК ИСПРАВИТЬ ТЧК", "ALBINELE AU LOCUINȚĂ STOP APICULTORUL NU STOP CORECTAȚI STOP"}},
            {{"Village School", "Dorfschule", "École du village", "Сельская школа", "Școala din sat"}},
            {{"CHILDREN HAVE LEARNED EVERYTHING ABOUT MUD STOP BUILD CLASSROOMS STOP", "KINDER HABEN ALLES ÜBER SCHLAMM GELERNT STOP KLASSENZIMMER BAUEN STOP", "LES ENFANTS SAVENT TOUT SUR LA BOUE STOP CONSTRUIRE SALLES DE CLASSE STOP", "ДЕТИ ИЗУЧИЛИ О ГРЯЗИ ВСЁ ТЧК ПОСТРОИТЬ КЛАССЫ ТЧК", "COPIII AU ÎNVĂȚAT TOTUL DESPRE NOROI STOP CONSTRUIȚI SĂLI DE CLASĂ STOP"}},
            {{"Public Bathhouse", "Öffentliches Badehaus", "Bains publics", "Общественная баня", "Baia publică"}},
            {{"CITIZENS REPORT SMELL OF ONION STOP MINISTRY SEES NO PROBLEM STOP BUILD BATHHOUSE ANYWAY STOP", "BÜRGER MELDEN ZWIEBELGERUCH STOP MINISTERIUM SIEHT KEIN PROBLEM STOP TROTZDEM BADEHAUS BAUEN STOP", "LES CITOYENS SIGNALENT UNE ODEUR D'OIGNON STOP LE MINISTÈRE N'Y VOIT AUCUN MAL STOP CONSTRUIRE LES BAINS QUAND MÊME STOP", "ГРАЖДАНЕ СООБЩАЮТ О ЗАПАХЕ ЛУКА ТЧК МИНИСТЕРСТВО ПРОБЛЕМЫ НЕ ВИДИТ ТЧК БАНЮ ВСЁ РАВНО ПОСТРОИТЬ ТЧК", "CETĂȚENII SEMNALEAZĂ MIROS DE CEAPĂ STOP MINISTERUL NU VEDE PROBLEMA STOP CONSTRUIȚI TOTUȘI BAIA STOP"}},
            {{"Onion Warehouse", "Zwiebellager", "Entrepôt à oignons", "Луковый склад", "Depozit de ceapă"}},
            {{"HARVEST EXCEEDS PLAN STOP PLAN HAD NO ROOF STOP KEEP LIGHT OUT STOP", "ERNTE ÜBERTRIFFT DEN PLAN STOP PLAN HATTE KEIN DACH STOP KEIN LICHT HINEINLASSEN STOP", "LA RÉCOLTE DÉPASSE LE PLAN STOP LE PLAN N'AVAIT PAS DE TOIT STOP PAS DE LUMIÈRE STOP", "УРОЖАЙ ПРЕВЫСИЛ ПЛАН ТЧК У ПЛАНА НЕ БЫЛО КРЫШИ ТЧК СВЕТ НЕ ПУСКАТЬ ТЧК", "RECOLTA DEPĂȘEȘTE PLANUL STOP PLANUL NU AVEA ACOPERIȘ STOP FĂRĂ LUMINĂ STOP"}},
            {{"House of Culture", "Kulturhaus", "Maison de la culture", "Дом культуры", "Casa de cultură"}},
            {{"CULTURE ARRIVES BY TRUCK STOP IT NEEDS A HOUSE STOP ACCORDION INCLUDED STOP", "KULTUR KOMMT PER LASTWAGEN STOP SIE BRAUCHT EIN HAUS STOP AKKORDEON INBEGRIFFEN STOP", "LA CULTURE ARRIVE EN CAMION STOP IL LUI FAUT UNE MAISON STOP ACCORDÉON COMPRIS STOP", "КУЛЬТУРУ ПРИВЕЗУТ НА ГРУЗОВИКЕ ТЧК ЕЙ НУЖЕН ДОМ ТЧК БАЯН ПРИЛАГАЕТСЯ ТЧК", "CULTURA SOSEȘTE CU CAMIONUL STOP ARE NEVOIE DE O CASĂ STOP ACORDEON INCLUS STOP"}},
            {{"Workers' Hostel", "Arbeiterwohnheim", "Foyer des travailleurs", "Рабочее общежитие", "Cămin muncitoresc"}},
            {{"WORKERS SLEEP IN SHIFTS IN ONE BED STOP BUILD MORE ROOMS STOP BED FOLLOWS STOP", "ARBEITER SCHLAFEN SCHICHTWEISE IN EINEM BETT STOP MEHR ZIMMER BAUEN STOP BETT FOLGT STOP", "LES OUVRIERS DORMENT À TOUR DE RÔLE DANS UN LIT STOP CONSTRUIRE DES CHAMBRES STOP LIT SUIVRA STOP", "РАБОЧИЕ СПЯТ ПОСМЕННО В ОДНОЙ КРОВАТИ ТЧК ПОСТРОИТЬ БОЛЬШЕ КОМНАТ ТЧК КРОВАТЬ ВЫШЛЕМ ТЧК", "MUNCITORII DORM ÎN SCHIMBURI ÎNTR-UN PAT STOP CONSTRUIȚI MAI MULTE CAMERE STOP PATUL URMEAZĂ STOP"}},
            {{"Pickling Works", "Einlegewerk", "Conserverie d'oignons", "Засолочный цех", "Fabrica de murături"}},
            {{"ONIONS WISH TO BE PICKLED STOP NEIGHBOURS WISH FOR WALLS STOP", "ZWIEBELN MÖCHTEN EINGELEGT WERDEN STOP NACHBARN MÖCHTEN WÄNDE STOP", "LES OIGNONS VEULENT DU VINAIGRE STOP LES VOISINS VEULENT DES MURS STOP", "ЛУК ЖЕЛАЕТ БЫТЬ ЗАСОЛЕННЫМ ТЧК СОСЕДИ ЖЕЛАЮТ СТЕН ТЧК", "CEPELE VOR LA MURAT STOP VECINII VOR PEREȚI STOP"}},
            {{"Repair Workshop", "Reparaturwerkstatt", "Atelier de réparation", "Ремонтная мастерская", "Atelier de reparații"}},
            {{"TRACTOR HAS WAITED SINCE LAST PLAN STOP BUILD WORKSHOP AROUND IT STOP", "TRAKTOR WARTET SEIT DEM LETZTEN PLAN STOP WERKSTATT UM IHN HERUM BAUEN STOP", "LE TRACTEUR ATTEND DEPUIS LE DERNIER PLAN STOP CONSTRUIRE L'ATELIER AUTOUR STOP", "ТРАКТОР ЖДЁТ С ПРОШЛОЙ ПЯТИЛЕТКИ ТЧК ПОСТРОИТЬ МАСТЕРСКУЮ ВОКРУГ НЕГО ТЧК", "TRACTORUL AȘTEAPTĂ DE LA PLANUL TRECUT STOP CONSTRUIȚI ATELIERUL ÎN JURUL LUI STOP"}},
            {{"District Polyclinic", "Bezirkspoliklinik", "Polyclinique du district", "Районная поликлиника", "Policlinica raională"}},
            {{"DOCTOR PRESCRIBES FRESH AIR AND CONCRETE STOP SUPPLY THE CONCRETE STOP", "ARZT VERSCHREIBT FRISCHE LUFT UND BETON STOP BETON LIEFERN STOP", "LE MÉDECIN PRESCRIT AIR FRAIS ET BÉTON STOP FOURNIR LE BÉTON STOP", "ВРАЧ ПРОПИСАЛ СВЕЖИЙ ВОЗДУХ И БЕТОН ТЧК БЕТОН ОБЕСПЕЧИТЬ ТЧК", "DOCTORUL PRESCRIE AER CURAT ȘI BETON STOP FURNIZAȚI BETONUL STOP"}},
            {{"Residential Block", "Wohnblock", "Immeuble d'habitation", "Жилой дом", "Bloc de locuințe"}},
            {{"NINETY FAMILIES SHARE ONE KITCHEN STOP THEY NO LONGER SPEAK STOP BUILD MORE KITCHENS STOP", "NEUNZIG FAMILIEN TEILEN EINE KÜCHE STOP SIE REDEN NICHT MEHR STOP MEHR KÜCHEN BAUEN STOP", "QUATRE-VINGT-DIX FAMILLES POUR UNE CUISINE STOP ELLES NE SE PARLENT PLUS STOP CONSTRUIRE DES CUISINES STOP", "ДЕВЯНОСТО СЕМЕЙ НА ОДНОЙ КУХНЕ ТЧК УЖЕ НЕ РАЗГОВАРИВАЮТ ТЧК ПОСТРОИТЬ БОЛЬШЕ КУХОНЬ ТЧК", "NOUĂZECI DE FAMILII ÎMPART O BUCĂTĂRIE STOP NU-ȘI MAI VORBESC STOP CONSTRUIȚI MAI MULTE BUCĂTĂRII STOP"}},
            {{"Terraced House of Tomorrow", "Terrassenhaus von morgen", "Maison en terrasses de demain", "Террасный дом будущего", "Casa cu terase de mâine"}},
            {{"ARCHITECT DROPPED THE MODEL STOP MINISTER LIKED IT STOP BUILD AS DROPPED STOP", "ARCHITEKT LIESS DAS MODELL FALLEN STOP MINISTER WAR BEGEISTERT STOP SO BAUEN STOP", "L'ARCHITECTE A LAISSÉ TOMBER LA MAQUETTE STOP LE MINISTRE A AIMÉ STOP CONSTRUIRE TEL QUEL STOP", "АРХИТЕКТОР УРОНИЛ МАКЕТ ТЧК МИНИСТРУ ПОНРАВИЛОСЬ ТЧК СТРОИТЬ КАК УПАЛО ТЧК", "ARHITECTUL A SCĂPAT MACHETA STOP MINISTRULUI I-A PLĂCUT STOP CONSTRUIȚI AȘA CUM A CĂZUT STOP"}},
            {{"Grand Onion Hotel", "Grandhotel Zwiebel", "Grand Hôtel de l'Oignon", "Гранд-отель «Луковица»", "Marele Hotel Ceapa"}},
            {{"FOREIGN GUEST EXPECTED STOP ONE STOP HE MUST SEE MANY WINDOWS STOP", "AUSLÄNDISCHER GAST ERWARTET STOP EINER STOP ER SOLL VIELE FENSTER SEHEN STOP", "VISITEUR ÉTRANGER ATTENDU STOP UN SEUL STOP IL DOIT VOIR BEAUCOUP DE FENÊTRES STOP", "ОЖИДАЕТСЯ ИНОСТРАННЫЙ ГОСТЬ ТЧК ОДИН ТЧК ДОЛЖЕН УВИДЕТЬ МНОГО ОКОН ТЧК", "SE AȘTEAPTĂ UN OASPETE STRĂIN STOP UNUL STOP TREBUIE SĂ VADĂ MULTE FERESTRE STOP"}},
            {{"Institute of Applied Onions", "Institut für angewandte Zwiebeln", "Institut des oignons appliqués", "Институт прикладного луковедения", "Institutul de cepe aplicate"}},
            {{"SCIENTISTS CRY AT WORK STOP CAUSE UNDER INVESTIGATION STOP BUILD THEM AN INSTITUTE STOP", "WISSENSCHAFTLER WEINEN BEI DER ARBEIT STOP URSACHE WIRD UNTERSUCHT STOP INSTITUT BAUEN STOP", "LES SAVANTS PLEURENT AU TRAVAIL STOP CAUSE À L'ÉTUDE STOP LEUR CONSTRUIRE UN INSTITUT STOP", "УЧЁНЫЕ ПЛАЧУТ НА РАБОТЕ ТЧК ПРИЧИНА ВЫЯСНЯЕТСЯ ТЧК ПОСТРОИТЬ ИМ ИНСТИТУТ ТЧК", "SAVANȚII PLÂNG LA SERVICIU STOP CAUZA SE CERCETEAZĂ STOP CONSTRUIȚI-LE UN INSTITUT STOP"}},
            {{"Ministry Annex", "Ministeriumsanbau", "Annexe du ministère", "Пристройка министерства", "Anexa ministerului"}},
            {{"MINISTRY OF FORMS HAS RUN OUT OF ROOM FOR FORMS STOP FORM FOR THIS REQUEST FOLLOWS STOP", "FORMULARMINISTERIUM HAT KEINEN PLATZ MEHR FÜR FORMULARE STOP FORMULAR FÜR DIESEN ANTRAG FOLGT STOP", "LE MINISTÈRE DES FORMULAIRES N'A PLUS DE PLACE POUR SES FORMULAIRES STOP FORMULAIRE DE DEMANDE SUIVRA STOP", "МИНИСТЕРСТВУ БЛАНКОВ НЕГДЕ ХРАНИТЬ БЛАНКИ ТЧК БЛАНК ЭТОГО ЗАПРОСА ВЫШЛЕМ ТЧК", "MINISTERUL FORMULARELOR NU MAI ARE LOC DE FORMULARE STOP FORMULARUL ACESTEI CERERI URMEAZĂ STOP"}},
            {{"Central Onion Silo", "Zentrales Zwiebelsilo", "Silo central à oignons", "Центральное луковое хранилище", "Silozul central de ceapă"}},
            {{"STRATEGIC RESERVE LIES IN THE OPEN STOP SPIES HAVE ALREADY WEPT STOP NO WINDOWS STOP", "STRATEGISCHE RESERVE LIEGT IM FREIEN STOP SPIONE HABEN BEREITS GEWEINT STOP KEINE FENSTER STOP", "LA RÉSERVE STRATÉGIQUE EST À L'AIR LIBRE STOP DES ESPIONS ONT DÉJÀ PLEURÉ STOP PAS DE FENÊTRES STOP", "СТРАТЕГИЧЕСКИЙ ЗАПАС ЛЕЖИТ ПОД ОТКРЫТЫМ НЕБОМ ТЧК ШПИОНЫ УЖЕ ПЛАКАЛИ ТЧК БЕЗ ОКОН ТЧК", "REZERVA STRATEGICĂ STĂ SUB CERUL LIBER STOP SPIONII AU PLÂNS DEJA STOP FĂRĂ FERESTRE STOP"}},
            {{"Sanatorium Healthy Bulb", "Sanatorium Gesunde Knolle", "Sanatorium du Bulbe Sain", "Санаторий «Здоровая луковица»", "Sanatoriul Bulbul Sănătos"}},
            {{"HEROES OF LABOUR NEED REST STOP NOISE OF CONSTRUCTION WILL SOOTHE THEM STOP", "HELDEN DER ARBEIT BRAUCHEN RUHE STOP BAULÄRM WIRD SIE BERUHIGEN STOP", "LES HÉROS DU TRAVAIL ONT BESOIN DE REPOS STOP LE BRUIT DU CHANTIER LES APAISERA STOP", "ГЕРОЯМ ТРУДА НУЖЕН ОТДЫХ ТЧК ШУМ СТРОЙКИ ИХ УСПОКОИТ ТЧК", "EROII MUNCII AU NEVOIE DE ODIHNĂ STOP ZGOMOTUL ȘANTIERULUI ÎI VA LINIȘTI STOP"}},
            {{"Monument to the Unknown Rat", "Denkmal der unbekannten Ratte", "Monument au rat inconnu", "Памятник неизвестной крысе", "Monumentul șobolanului necunoscut"}},
            {{"MONUMENT MUST BE HABITABLE STOP HOUSING PLAN IS BEHIND STOP COMBINE BOTH STOP", "DENKMAL MUSS BEWOHNBAR SEIN STOP WOHNUNGSPLAN IST IM RÜCKSTAND STOP BEIDES VERBINDEN STOP", "LE MONUMENT DOIT ÊTRE HABITABLE STOP LE PLAN LOGEMENT EST EN RETARD STOP COMBINER LES DEUX STOP", "ПАМЯТНИК ДОЛЖЕН БЫТЬ ЖИЛЫМ ТЧК ЖИЛИЩНЫЙ ПЛАН ОТСТАЁТ ТЧК СОВМЕСТИТЬ ТЧК", "MONUMENTUL TREBUIE SĂ FIE LOCUIBIL STOP PLANUL DE LOCUINȚE E ÎN URMĂ STOP COMBINAȚI-LE STOP"}},
            {{"PLOT IS ACROSS THE RIVER STOP", "BAUPLATZ LIEGT ÜBER DEM FLUSS STOP", "LE TERRAIN EST DE L'AUTRE CÔTÉ DU FLEUVE STOP", "УЧАСТОК ЗА РЕКОЙ ТЧК", "TERENUL E PESTE RÂU STOP"}},
            {{"HURRY STOP", "BEEILUNG STOP", "FAITES VITE STOP", "СРОЧНО ТЧК", "GRĂBIȚI-VĂ STOP"}},
            {{"NO EXCUSES STOP", "KEINE AUSREDEN STOP", "PAS D'EXCUSES STOP", "ОТГОВОРКИ НЕ ПРИНИМАЮТСЯ ТЧК", "FĂRĂ SCUZE STOP"}},
            {{"DO NOT REPLY STOP", "NICHT ANTWORTEN STOP", "NE PAS RÉPONDRE STOP", "НЕ ОТВЕЧАТЬ ТЧК", "NU RĂSPUNDEȚI STOP"}},
            {{"PHOTOGRAPHER ARRIVES FRIDAY STOP", "FOTOGRAF KOMMT AM FREITAG STOP", "LE PHOTOGRAPHE ARRIVE VENDREDI STOP", "ФОТОГРАФ ПРИЕДЕТ В ПЯТНИЦУ ТЧК", "FOTOGRAFUL VINE VINERI STOP"}},
            {{"LAST BRIGADE SENDS REGARDS FROM HOSPITAL STOP", "LETZTE BRIGADE GRÜSST AUS DEM KRANKENHAUS STOP", "LA BRIGADE PRÉCÉDENTE VOUS SALUE DE L'HÔPITAL STOP", "ПРОШЛАЯ БРИГАДА ШЛЁТ ПРИВЕТ ИЗ БОЛЬНИЦЫ ТЧК", "BRIGADA TRECUTĂ VĂ SALUTĂ DIN SPITAL STOP"}},
            {{"ONIONS ARE COUNTING ON YOU STOP", "DIE ZWIEBELN ZÄHLEN AUF EUCH STOP", "LES OIGNONS COMPTENT SUR VOUS STOP", "ЛУК НА ВАС НАДЕЕТСЯ ТЧК", "CEPELE SE BAZEAZĂ PE VOI STOP"}},
            {{"PREVIOUS TELEGRAM WAS A MISTAKE STOP", "VORIGES TELEGRAMM WAR EIN IRRTUM STOP", "LE TÉLÉGRAMME PRÉCÉDENT ÉTAIT UNE ERREUR STOP", "ПРЕДЫДУЩАЯ ТЕЛЕГРАММА БЫЛА ОШИБКОЙ ТЧК", "TELEGRAMA ANTERIOARĂ A FOST O GREȘEALĂ STOP"}},
            {{"NEW", "NEU", "NOUVEAU", "НОВЫЙ", "NOU"}},
            {{"%s No. %d", "%s Nr. %d", "%s n° %d", "%s № %d", "%s nr. %d"}},
            {{"Norm No. 1: The Bus Shelter of the People", "Norm Nr. 1: Das Wartehäuschen des Volkes", "Norme n° 1 : l'abribus du peuple", "Норма № 1: Народная остановка", "Norma nr. 1: Stația poporului"}},
            {{"COMRADES WAIT IN RAIN STOP BUILD SHELTER STOP THREE WALLS ONE ROOF STOP", "GENOSSEN WARTEN IM REGEN STOP UNTERSTAND BAUEN STOP DREI WÄNDE EIN DACH STOP", "CAMARADES ATTENDENT SOUS LA PLUIE STOP CONSTRUIRE ABRI STOP TROIS MURS UN TOIT STOP",
              "ТОВАРИЩИ ЖДУТ ПОД ДОЖДЁМ ТЧК ПОСТРОИТЬ НАВЕС ТЧК ТРИ СТЕНЫ ОДНА КРЫША ТЧК", "TOVARĂȘII AȘTEAPTĂ ÎN PLOAIE STOP CONSTRUIȚI ADĂPOST STOP TREI PEREȚI UN ACOPERIȘ STOP"}},
            {{"Housing Unit \"Little Bulb\"", "Wohneinheit „Zwiebelchen“", "Logement « Petit Bulbe »", "Жилой модуль «Луковка»", "Locuința „Cepșoara”"}},
            {{"FAMILY OF SIX DELIGHTED TO RECEIVE ONE ROOM STOP INCLUDE DOOR STOP WINDOW ALSO STOP", "SECHSKÖPFIGE FAMILIE FREUT SICH AUF EIN ZIMMER STOP TÜR EINPLANEN STOP FENSTER AUCH STOP", "FAMILLE DE SIX RAVIE DE RECEVOIR UNE PIÈCE STOP PRÉVOIR PORTE STOP FENÊTRE AUSSI STOP",
              "СЕМЬЯ ИЗ ШЕСТИ В ВОСТОРГЕ ОТ ОДНОЙ КОМНАТЫ ТЧК ПРЕДУСМОТРЕТЬ ДВЕРЬ ТЧК ОКНО ТОЖЕ ТЧК", "FAMILIE DE ȘASE ÎNCÂNTATĂ DE O CAMERĂ STOP INCLUDEȚI UȘĂ STOP ȘI FEREASTRĂ STOP"}},
            {{"Communal Stairwell Block A", "Gemeinschaftstreppenhaus Block A", "Cage d'escalier commune, bloc A", "Общий подъезд, корпус А", "Casa scării comune, blocul A"}},
            {{"STAIRS NOT YET APPROVED STOP BUILD TWO ROOMS ANYWAY STOP ONIONS MUST STAY DRY STOP", "TREPPE NOCH NICHT GENEHMIGT STOP TROTZDEM ZWEI ZIMMER BAUEN STOP ZWIEBELN MÜSSEN TROCKEN BLEIBEN STOP", "ESCALIER PAS ENCORE APPROUVÉ STOP CONSTRUIRE DEUX PIÈCES QUAND MÊME STOP LES OIGNONS DOIVENT RESTER AU SEC STOP",
              "ЛЕСТНИЦА ЕЩЁ НЕ УТВЕРЖДЕНА ТЧК ВСЁ РАВНО СТРОИТЬ ДВЕ КОМНАТЫ ТЧК ЛУК ДОЛЖЕН БЫТЬ СУХИМ ТЧК", "SCARA NU ESTE ÎNCĂ APROBATĂ STOP CONSTRUIȚI TOTUȘI DOUĂ CAMERE STOP CEPELE TREBUIE SĂ STEA USCATE STOP"}},
            {{"Five-Year Plan in One Afternoon", "Fünfjahresplan an einem Nachmittag", "Plan quinquennal en un après-midi", "Пятилетка за полдня", "Planul cincinal într-o după-amiază"}},
            {{"TWO FLOORS STOP FOUR ROOMS STOP MINISTER VISITS AT SUPPER STOP NO EXCUSES STOP", "ZWEI STOCKWERKE STOP VIER ZIMMER STOP MINISTER KOMMT ZUM ABENDESSEN STOP KEINE AUSREDEN STOP", "DEUX ÉTAGES STOP QUATRE PIÈCES STOP LE MINISTRE PASSE AU SOUPER STOP AUCUNE EXCUSE STOP",
              "ДВА ЭТАЖА ТЧК ЧЕТЫРЕ КОМНАТЫ ТЧК МИНИСТР БУДЕТ К УЖИНУ ТЧК ОТГОВОРКИ НЕ ПРИНИМАЮТСЯ ТЧК", "DOUĂ ETAJE STOP PATRU CAMERE STOP MINISTRUL VINE LA CINĂ STOP FĂRĂ SCUZE STOP"}},
            {{"Dacha for the Deputy Onion", "Datscha für die Vizezwiebel", "Datcha pour l'oignon adjoint", "Дача для заместителя Лука", "Dacea pentru ceapa adjunctă"}},
            {{"DEPUTY REQUIRES PEACE AND QUIET STOP PLOT IS ACROSS THE RIVER STOP ROOF BY SUNSET STOP BRING THE CRANE STOP", "STELLVERTRETER BRAUCHT RUHE STOP GRUNDSTÜCK LIEGT JENSEITS DES FLUSSES STOP DACH BIS SONNENUNTERGANG STOP KRAN MITBRINGEN STOP",
              "L'ADJOINT EXIGE LE CALME STOP TERRAIN DE L'AUTRE CÔTÉ DE LA RIVIÈRE STOP TOIT AVANT LE COUCHER DU SOLEIL STOP APPORTER LA GRUE STOP", "ЗАМЕСТИТЕЛЮ НУЖЕН ПОКОЙ ТЧК УЧАСТОК ЗА РЕКОЙ ТЧК КРЫША К ЗАКАТУ ТЧК КРАН ВЗЯТЬ С СОБОЙ ТЧК",
              "ADJUNCTUL ARE NEVOIE DE LINIȘTE STOP TERENUL E PESTE RÂU STOP ACOPERIȘ PÂNĂ LA APUS STOP ADUCEȚI MACARAUA STOP"}},
            {{"Free Yard", "Freie Baustelle", "Chantier libre", "Свободная стройка", "Șantier liber"}},
            {{"NO ORDERS TODAY STOP THE MINISTRY IS ON HOLIDAY STOP BUILD WHAT YOU LIKE STOP", "HEUTE KEINE AUFTRÄGE STOP DAS MINISTERIUM HAT FEIERTAG STOP BAUT WAS IHR WOLLT STOP", "PAS DE COMMANDE AUJOURD'HUI STOP LE MINISTÈRE EST EN CONGÉ STOP CONSTRUISEZ CE QUE VOUS VOULEZ STOP",
              "СЕГОДНЯ БЕЗ ЗАКАЗОВ ТЧК У МИНИСТЕРСТВА ПРАЗДНИК ТЧК СТРОЙТЕ ЧТО ХОТИТЕ ТЧК", "AZI FĂRĂ COMENZI STOP MINISTERUL E ÎN SĂRBĂTOARE STOP CONSTRUIȚI CE VREȚI STOP"}},
            {{"Warming Hut No. 7", "Wärmestube Nr. 7", "Refuge chauffé n° 7", "Пункт обогрева № 7", "Baraca de încălzire nr. 7"}},
            {{"METEOROLOGIST REPORTS IT IS COLD STOP MINISTRY CONFIRMS STOP BUILD HIM A ROOM STOP", "METEOROLOGE MELDET KÄLTE STOP MINISTERIUM BESTÄTIGT STOP BAUT IHM EIN ZIMMER STOP", "LE MÉTÉOROLOGUE SIGNALE QU'IL FAIT FROID STOP LE MINISTÈRE CONFIRME STOP CONSTRUISEZ-LUI UNE PIÈCE STOP",
              "МЕТЕОРОЛОГ СООБЩАЕТ ЧТО ХОЛОДНО ТЧК МИНИСТЕРСТВО ПОДТВЕРЖДАЕТ ТЧК ПОСТРОИТЬ ЕМУ КОМНАТУ ТЧК", "METEOROLOGUL RAPORTEAZĂ CĂ E FRIG STOP MINISTERUL CONFIRMĂ STOP CONSTRUIȚI-I O CAMERĂ STOP"}},
            {{"Bus Stop Where No Bus Goes", "Haltestelle, an der kein Bus hält", "Arrêt de bus sans bus", "Остановка, куда не ходит автобус", "Stația unde nu vine autobuzul"}},
            {{"ROAD ARRIVES NEXT DECADE STOP PASSENGERS ALREADY QUEUEING STOP BUILD WIDE SHELTER STOP", "STRASSE KOMMT IM NÄCHSTEN JAHRZEHNT STOP FAHRGÄSTE STEHEN SCHON AN STOP BREITEN UNTERSTAND BAUEN STOP", "LA ROUTE ARRIVE DANS DIX ANS STOP LES PASSAGERS FONT DÉJÀ LA QUEUE STOP CONSTRUIRE UN LARGE ABRI STOP",
              "ДОРОГА БУДЕТ ЧЕРЕЗ ДЕСЯТЬ ЛЕТ ТЧК ПАССАЖИРЫ УЖЕ В ОЧЕРЕДИ ТЧК СТРОИТЬ ШИРОКИЙ НАВЕС ТЧК", "DRUMUL VINE ÎN DECENIUL VIITOR STOP PASAGERII STAU DEJA LA COADĂ STOP CONSTRUIȚI ADĂPOST LARG STOP"}},
            {{"Polar Station Onion-4", "Polarstation Zwiebel-4", "Station polaire Oignon-4", "Полярная станция «Лук-4»", "Stația polară Ceapa-4"}},
            {{"THREE ROOMS BELOW STOP ONE ROOM ABOVE FOR LOOKING AT SNOW STOP SNOW WILL BE PROVIDED STOP", "UNTEN DREI ZIMMER STOP OBEN EINES ZUM SCHNEE ANSEHEN STOP SCHNEE WIRD GESTELLT STOP", "TROIS PIÈCES EN BAS STOP UNE EN HAUT POUR REGARDER LA NEIGE STOP LA NEIGE SERA FOURNIE STOP",
              "ВНИЗУ ТРИ КОМНАТЫ ТЧК НАВЕРХУ ОДНА ЧТОБЫ СМОТРЕТЬ НА СНЕГ ТЧК СНЕГ БУДЕТ ПРЕДОСТАВЛЕН ТЧК", "TREI CAMERE JOS STOP UNA SUS PENTRU PRIVIT ZĂPADA STOP ZĂPADA VA FI FURNIZATĂ STOP"}},
            {{"Canteen of the Cosmonaut Onions", "Kantine der Kosmonautenzwiebeln", "Cantine des oignons cosmonautes", "Столовая космических луковиц", "Cantina cepelor cosmonaute"}},
            {{"COSMONAUTS LAND HUNGRY STOP THREE ROOMS ONE KITCHEN STOP SOUP IS ONION STOP", "KOSMONAUTEN LANDEN HUNGRIG STOP DREI RÄUME EINE KÜCHE STOP ES GIBT ZWIEBELSUPPE STOP", "LES COSMONAUTES ATTERRISSENT AFFAMÉS STOP TROIS PIÈCES UNE CUISINE STOP SOUPE À L'OIGNON STOP",
              "КОСМОНАВТЫ ПРИЗЕМЛЯЮТСЯ ГОЛОДНЫМИ ТЧК ТРИ КОМНАТЫ ОДНА КУХНЯ ТЧК СУП ЛУКОВЫЙ ТЧК", "COSMONAUȚII ATERIZEAZĂ FLĂMÂNZI STOP TREI CAMERE O BUCĂTĂRIE STOP SUPA E DE CEAPĂ STOP"}},
            {{"Microdistrict Block K-4", "Mikrorajon Block K-4", "Microdistrict, bloc K-4", "Микрорайон, корпус К-4", "Microraion, blocul K-4"}},
            {{"FOUR FLOORS STOP EIGHT FLATS STOP EIGHTY FAMILIES ALREADY HAVE THE KEYS STOP HURRY STOP", "VIER STOCKWERKE STOP ACHT WOHNUNGEN STOP ACHTZIG FAMILIEN HABEN SCHON DIE SCHLÜSSEL STOP BEEILUNG STOP", "QUATRE ÉTAGES STOP HUIT APPARTEMENTS STOP QUATRE-VINGTS FAMILLES ONT DÉJÀ LES CLÉS STOP VITE STOP",
              "ЧЕТЫРЕ ЭТАЖА ТЧК ВОСЕМЬ КВАРТИР ТЧК КЛЮЧИ УЖЕ У ВОСЬМИДЕСЯТИ СЕМЕЙ ТЧК СПЕШИТЕ ТЧК", "PATRU ETAJE STOP OPT APARTAMENTE STOP OPTZECI DE FAMILII AU DEJA CHEILE STOP GRĂBIȚI-VĂ STOP"}},
            {{"House of a Thousand Onions", "Haus der tausend Zwiebeln", "Maison aux mille oignons", "Дом тысячи луковиц", "Casa celor o mie de cepe"}},
            {{"FIVE FLOORS IN THE STEPPE STOP VISIBLE FROM SPACE IF SPACE LOOKS CLOSELY STOP", "FÜNF STOCKWERKE IN DER STEPPE STOP AUS DEM ALL SICHTBAR WENN DAS ALL GENAU HINSIEHT STOP", "CINQ ÉTAGES DANS LA STEPPE STOP VISIBLE DEPUIS L'ESPACE SI L'ESPACE REGARDE BIEN STOP",
              "ПЯТЬ ЭТАЖЕЙ В СТЕПИ ТЧК ВИДНО ИЗ КОСМОСА ЕСЛИ КОСМОС ПРИГЛЯДИТСЯ ТЧК", "CINCI ETAJE ÎN STEPĂ STOP VIZIBIL DIN SPAȚIU DACĂ SPAȚIUL SE UITĂ ATENT STOP"}},
            {{"The Northern Colossus", "Der nördliche Koloss", "Le colosse du Nord", "Северный колосс", "Colosul nordului"}},
            {{"FIVE FLOORS FIFTEEN ROOMS STOP BEARS HAVE BEEN INFORMED STOP HISTORY IS WATCHING STOP BRING GLOVES STOP", "FÜNF STOCKWERKE FÜNFZEHN ZIMMER STOP BÄREN SIND INFORMIERT STOP DIE GESCHICHTE SIEHT ZU STOP HANDSCHUHE MITBRINGEN STOP",
              "CINQ ÉTAGES QUINZE PIÈCES STOP LES OURS SONT PRÉVENUS STOP L'HISTOIRE NOUS REGARDE STOP APPORTER DES GANTS STOP", "ПЯТЬ ЭТАЖЕЙ ПЯТНАДЦАТЬ КОМНАТ ТЧК МЕДВЕДИ ПРЕДУПРЕЖДЕНЫ ТЧК ИСТОРИЯ СМОТРИТ ТЧК ВЗЯТЬ ПЕРЧАТКИ ТЧК",
              "CINCI ETAJE CINCISPREZECE CAMERE STOP URȘII AU FOST ANUNȚAȚI STOP ISTORIA NE PRIVEȘTE STOP ADUCEȚI MĂNUȘI STOP"}},

            // --- help ---
            {{"1. Cement truck, hopper at the back: 1 cement, 2 sand, 2 gravel, 1 water\n"
              "2. Start the drum, then pour from the chute or fill buckets there\n"
              "3. Mold: drop in rebar, then 2 buckets of concrete\n"
              "4. Jump on it, open the steam, demold\n"
              "5. Haul or crane it into a blue ghost. Molds roll, hang and ride along\n"
              "6. Mortar it with a trowel\n"
              "Loads that crash into the building knock parts out, mortar or not.\n"
              "Heavy things kill. F1 hides this   F5 respawn   Esc menu",
              "1. Betonmischer, Trichter hinten: 1 Zement, 2 Sand, 2 Kies, 1 Wasser\n"
              "2. Trommel starten, dann über die Rutsche gießen oder Eimer füllen\n"
              "3. Schalung: Bewehrung hinein, dann 2 Eimer Beton\n"
              "4. Draufspringen, Dampf aufdrehen, ausschalen\n"
              "5. Mit Muskeln oder Kran in den blauen Umriss setzen. Schalungen rollen und fahren mit\n"
              "6. Mit der Kelle vermörteln\n"
              "Lasten, die ins Gebäude krachen, schlagen Teile heraus, Mörtel hin oder her.\n"
              "Schweres tötet. F1 blendet dies aus   F5 neu starten   Esc Menü",
              "1. Camion toupie, trémie à l'arrière : 1 ciment, 2 sable, 2 gravier, 1 eau\n"
              "2. Démarrer la toupie, puis couler par la goulotte ou remplir des seaux\n"
              "3. Moule : ferraillage d'abord, puis 2 seaux de béton\n"
              "4. Sauter dessus, ouvrir la vapeur, démouler\n"
              "5. Porter ou gruter dans un fantôme bleu. Les moules roulent et voyagent aussi\n"
              "6. Fixer au mortier avec une truelle\n"
              "Une charge qui percute le bâtiment en arrache des morceaux, mortier ou pas.\n"
              "Le lourd tue. F1 masque ceci   F5 réapparaître   Échap menu",
              "1. Бетономешалка, воронка сзади: 1 цемент, 2 песка, 2 щебня, 1 вода\n"
              "2. Запусти барабан, потом лей через лоток или наполняй вёдра\n"
              "3. Форма: сначала арматура, потом 2 ведра бетона\n"
              "4. Попрыгай сверху, открой пар, сними с формы\n"
              "5. Дотащи или подними краном в синий контур. Формы катаются и ездят на грузовике\n"
              "6. Закрепи раствором с помощью кельмы\n"
              "Груз, врезавшийся в здание, выбивает детали, с раствором или без.\n"
              "Тяжёлое убивает. F1 скрыть   F5 возродиться   Esc меню",
              "1. Autobetonieră, pâlnia din spate: 1 ciment, 2 nisip, 2 pietriș, 1 apă\n"
              "2. Pornește toba, apoi toarnă prin jgheab sau umple găleți\n"
              "3. Cofraj: întâi armătura, apoi 2 găleți de beton\n"
              "4. Sari pe el, deschide aburul, decofrează\n"
              "5. Cară-l sau ridică-l cu macaraua în conturul albastru. Cofrajele se rostogolesc\n"
              "6. Fixează-l cu mortar, folosind mistria\n"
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
            {"%d floor", "%d floors", {{"%d floor", "%d floors", "%d floors"}, {"%d Stockwerk", "%d Stockwerke", "%d Stockwerke"}, {"%d étage", "%d étages", "%d étages"}, {"%d этаж", "%d этажа", "%d этажей"}, {"%d etaj", "%d etaje", "%d de etaje"}}},
            {"%d panel", "%d panels", {{"%d panel", "%d panels", "%d panels"}, {"%d Platte", "%d Platten", "%d Platten"}, {"%d panneau", "%d panneaux", "%d panneaux"}, {"%d панель", "%d панели", "%d панелей"}, {"%d panou", "%d panouri", "%d de panouri"}}},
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
