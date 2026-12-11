// Holy Bible for Nintendo Switch — 6-language UI strings, 66 book names & 12 plan phases
#pragma once
#include <string>

namespace hb {

enum UiLang {
    LANG_PT = 0,
    LANG_EN = 1,
    LANG_ES = 2,
    LANG_FR = 3,
    LANG_DE = 4,
    LANG_IT = 5,
    LANG_COUNT
};

inline constexpr const char* kUiLangLabels[LANG_COUNT] = {
    "Português", "English", "Español", "Français", "Deutsch", "Italiano"
};

struct UiStrings {
    const char* appTitle;
    const char* readingEdition;
    const char* continueReading;
    const char* openPage;
    const char* page;
    const char* pageAbbr;
    const char* verseOfDay;
    const char* indexTitle;
    const char* booksAndChapters;
    const char* oldAndNewTestament;
    const char* booksCount;
    const char* searchVerse;
    const char* searchSubtitle;
    const char* bookmarksTitle;
    const char* bookmarksSubtitle;
    const char* savedOne;
    const char* savedMany;
    const char* readingPlan;
    const char* bibleInOneYear;
    const char* day;
    const char* completed;
    const char* pending;
    const char* planCompleted;
    const char* settings;
    const char* settingsSubtitle;
    const char* readingSettings;
    const char* livePreview;
    const char* navigate;
    const char* open;
    const char* search;
    const char* back;
    const char* adjust;
    const char* quit;
    const char* oldTestament;
    const char* newTestament;
    const char* testament;
    const char* chooseChapter;
    const char* chapter;
    const char* chapters;
    const char* concordance;
    const char* typeSearch;
    const char* goToVerse;
    const char* filter;
    const char* allBible;
    const char* psalms;
    const char* gospels;
    const char* noResultsFor;
    const char* searchTip;
    const char* noBookmarks;
    const char* noBookmarksHint;
    const char* removeBookmark;
    const char* bookmarkToggle;
    const char* daysCompleted;
    const char* weekOf;
    const char* nextPending;
    const char* toggleDayDone;
    const char* jumpToNext;
    const char* planDayFinished;
    const char* markDayAndReturn;
    const char* turnPage;
    const char* guideHint;
    const char* railToggle;
    // Settings labels
    const char* setUiLang;
    const char* setTranslation;
    const char* setFontFamily;
    const char* setFontSize;
    const char* setChromeSize;
    const char* setGuideStyle;
    const char* setPaper;
    const char* setLayout;
    const char* setSpacing;
    const char* setSound;
    const char* on;
    const char* off;
    // Presets
    const char* fontFamilyNames[3];
    const char* fontNames[6];
    const char* chromeNames[3];
    const char* guideNames[7];
    const char* paperNames[4];
    const char* layoutNames[3];
    const char* spacingNames[3];
};

inline constexpr UiStrings kUi[LANG_COUNT] = {
    // 0: Português
    {
        "BÍBLIA SAGRADA", "Edição de Leitura", "CONTINUAR LEITURA", "Abrir página", "Página", "Pág.",
        "VERSÍCULO DO DIA", "ÍNDICE", "Livros e Capítulos", "Antigo e Novo Testamento", "66 livros",
        "Pesquisar Versículo", "Concordância e referências", "Marcadores e Favoritos", "Passagens salvas",
        "salvo", "salvos", "Plano de Leitura", "Bíblia em 1 Ano", "Dia", "Concluído", "Pendente",
        "Plano concluído!", "Configurações", "Papel, fontes, guia e idioma", "AJUSTES DE LEITURA",
        "PRÉVIA AO VIVO", "Navegar", "Abrir", "Pesquisar", "Voltar", "Alterar", "Sair",
        "Antigo Testamento", "Novo Testamento", "Testamento", "ESCOLHER CAPÍTULO", "capítulo", "capítulos",
        "Concordância", "Digitar busca", "Ir ao versículo", "Filtro", "Toda a Bíblia", "Salmos", "Evangelhos",
        "Nenhum versículo encontrado para", "Use palavras ou referências como \"Jo 3:16\" ou \"Sl 23\".",
        "Nenhum marcador salvo ainda.", "Durante a leitura, aperte ZL ou toque no fitilho para marcar.",
        "Remover", "Marcar", "de 365 dias", "SEMANA", "Próximo", "Marcar dia", "Próx. pendente",
        "Leitura do dia concluída!", "Concluir dia e voltar ao Plano", "Virar página", "Guia", "Barra lateral",
        "Idioma do app", "Tradução", "Fonte da Bíblia", "Tamanho da letra", "Detalhes da página", "Guia / Marca-texto",
        "Papel", "Formato", "Espaçamento", "Som de página", "Ligado", "Desligado",
        {"Noto Serif (Clássica)", "Livro (Tradicional)", "Atkinson (Conforto)"},
        {"Pequeno", "Médio", "Grande", "Muito grande", "Extra grande", "Gigante"},
        {"Normal", "Grande", "Muito grande"},
        {"Linha vinho", "Amarelo suave", "Âmbar suave", "Verde suave", "Rosa suave", "Linha tinta", "Desligado"},
        {"Marfim", "Branco", "Sépia", "Noturno"},
        {"Duas páginas", "Página única", "Barra lateral"},
        {"Compacto", "Confortável", "Amplo"}
    },
    // 1: English
    {
        "HOLY BIBLE", "Reading Edition", "CONTINUE READING", "Open page", "Page", "Pg.",
        "VERSE OF THE DAY", "INDEX", "Books & Chapters", "Old & New Testament", "66 books",
        "Search Verse", "Concordance & references", "Bookmarks & Favorites", "Saved passages",
        "saved", "saved", "Reading Plan", "Bible in 1 Year", "Day", "Completed", "Pending",
        "Plan completed!", "Settings", "Paper, fonts, guide & language", "READING SETTINGS",
        "LIVE PREVIEW", "Navigate", "Open", "Search", "Back", "Adjust", "Quit",
        "Old Testament", "New Testament", "Testament", "CHOOSE CHAPTER", "chapter", "chapters",
        "Concordance", "Type search", "Go to verse", "Filter", "Full Bible", "Psalms", "Gospels",
        "No verses found for", "Try words or references like \"John 3:16\" or \"Psa 23\".",
        "No bookmarks saved yet.", "While reading, press ZL or tap the ribbon to bookmark.",
        "Remove", "Bookmark", "of 365 days", "WEEK", "Next", "Toggle done", "Next unread",
        "Today's reading complete!", "Complete day & return to Plan", "Turn page", "Guide", "Sidebar",
        "App language", "Translation", "Bible font", "Bible font size", "Page details", "Reading guide",
        "Paper", "Layout", "Spacing", "Page sound", "On", "Off",
        {"Noto Serif (Classic)", "Book Serif", "Atkinson (Comfort)"},
        {"Small", "Medium", "Large", "Very large", "Extra large", "Giant"},
        {"Normal", "Large", "Very large"},
        {"Burgundy line", "Soft yellow", "Soft amber", "Soft green", "Soft rose", "Ink line", "Off"},
        {"Ivory", "White", "Sepia", "Night"},
        {"Two pages", "Single page", "Study rail"},
        {"Compact", "Comfortable", "Wide"}
    },
    // 2: Español
    {
        "SANTA BIBLIA", "Edición de Lectura", "CONTINUAR LECTURA", "Abrir página", "Página", "Pág.",
        "VERSÍCULO DEL DÍA", "ÍNDICE", "Libros y Capítulos", "Antiguo y Nuevo Testamento", "66 libros",
        "Buscar Versículo", "Concordancia y referencias", "Marcadores", "Pasajes guardados",
        "guardado", "guardados", "Plan de Lectura", "Biblia en 1 Año", "Día", "Completado", "Pendiente",
        "¡Plan completado!", "Ajustes", "Papel, fuentes, guía e idioma", "AJUSTES DE LECTURA",
        "VISTA PREVIA", "Navegar", "Abrir", "Buscar", "Volver", "Cambiar", "Salir",
        "Antiguo Testamento", "Nuevo Testamento", "Testamento", "ELEGIR CAPÍTULO", "capítulo", "capítulos",
        "Concordancia", "Escribir búsqueda", "Ir al versículo", "Filtro", "Toda la Biblia", "Salmos", "Evangelios",
        "No se encontraron versículos para", "Prueba palabras o referencias como \"Jn 3:16\" o \"Sal 23\".",
        "Aún no hay marcadores.", "Mientras lees, pulsa ZL o toca la cinta para marcar.",
        "Eliminar", "Marcar", "de 365 días", "SEMANA", "Siguiente", "Marcar día", "Sig. pendiente",
        "¡Lectura del día completada!", "Completar día y volver al Plan", "Pasar página", "Guía", "Barra lateral",
        "Idioma de la app", "Traducción", "Fuente bíblica", "Tamaño de letra", "Detalles de página", "Guía / Resaltador",
        "Papel", "Formato", "Interlineado", "Sonido de página", "Activado", "Desactivado",
        {"Noto Serif (Clásica)", "Libro (Tradicional)", "Atkinson (Confort)"},
        {"Pequeño", "Mediano", "Grande", "Muy grande", "Extra grande", "Gigante"},
        {"Normal", "Grande", "Muy grande"},
        {"Línea burdeos", "Amarillo suave", "Ámbar suave", "Verde suave", "Rosa suave", "Línea tinta", "Apagado"},
        {"Marfil", "Blanco", "Sepia", "Nocturno"},
        {"Dos páginas", "Página única", "Barra lateral"},
        {"Compacto", "Cómodo", "Amplio"}
    },
    // 3: Français
    {
        "SAINTE BIBLE", "Édition de Lecture", "CONTINUER LA LECTURE", "Ouvrir la page", "Page", "P.",
        "VERSET DU JOUR", "INDEX", "Livres et Chapitres", "Ancien et Nouveau Testament", "66 livres",
        "Rechercher un Verset", "Concordance et références", "Signets", "Passages enregistrés",
        "enregistré", "enregistrés", "Plan de Lecture", "Bible en 1 An", "Jour", "Terminé", "En attente",
        "Plan terminé !", "Paramètres", "Papier, polices, guide et langue", "PARAMÈTRES DE LECTURE",
        "APERÇU EN DIRECT", "Naviguer", "Ouvrir", "Rechercher", "Retour", "Modifier", "Quitter",
        "Ancien Testament", "Nouveau Testament", "Testament", "CHOISIR UN CHAPITRE", "chapitre", "chapitres",
        "Concordance", "Saisir recherche", "Aller au verset", "Filtre", "Toute la Bible", "Psaumes", "Évangiles",
        "Aucun verset trouvé pour", "Essayez un mot ou une référence comme \"Jn 3:16\" ou \"Ps 23\".",
        "Aucun signet enregistré.", "Pendant la lecture, appuyez sur ZL ou touchez le ruban.",
        "Supprimer", "Signet", "sur 365 jours", "SEMAINE", "Suivant", "Marquer jour", "Jour suivant",
        "Lecture du jour terminée !", "Valider le jour et revenir au Plan", "Tourner page", "Guide", "Barre latérale",
        "Langue de l'app", "Traduction", "Police biblique", "Taille de police", "Détails de page", "Guide / Surligneur",
        "Papier", "Format", "Interligne", "Son de page", "Activé", "Désactivé",
        {"Noto Serif (Classique)", "Livre (Classique)", "Atkinson (Confort)"},
        {"Petit", "Moyen", "Grand", "Très grand", "Extra grand", "Géant"},
        {"Normal", "Grand", "Très grand"},
        {"Ligne bordeaux", "Jaune doux", "Ambre doux", "Vert doux", "Rose doux", "Ligne encre", "Désactivé"},
        {"Ivoire", "Blanc", "Sépia", "Nuit"},
        {"Deux pages", "Page unique", "Barre latérale"},
        {"Compact", "Confortable", "Large"}
    },
    // 4: Deutsch
    {
        "DIE BIBEL", "Leseausgabe", "WEITERLESEN", "Seite öffnen", "Seite", "S.",
        "VERS DES TAGES", "VERZEICHNIS", "Bücher & Kapitel", "Altes & Neues Testament", "66 Bücher",
        "Vers suchen", "Konkordanz & Stellen", "Lesezeichen", "Gespeicherte Stellen",
        "gespeichert", "gespeichert", "Leseplan", "Bibel in 1 Jahr", "Tag", "Abgeschlossen", "Offen",
        "Plan abgeschlossen!", "Einstellungen", "Papier, Schrift, Zeile & Sprache", "LESEEINSTELLUNGEN",
        "LIVE-VORSCHAU", "Navigieren", "Öffnen", "Suchen", "Zurück", "Ändern", "Beenden",
        "Altes Testament", "Neues Testament", "Testament", "KAPITEL WÄHLEN", "Kapitel", "Kapitel",
        "Konkordanz", "Suche eingeben", "Zum Vers", "Filter", "Ganze Bibel", "Psalmen", "Evangelien",
        "Keine Verse gefunden für", "Suche nach Wörtern oder Stellen wie \"Joh 3:16\" oder \"Ps 23\".",
        "Noch keine Lesezeichen.", "Drücke beim Lesen ZL oder tippe auf das Leseband.",
        "Entfernen", "Merken", "von 365 Tagen", "WOCHE", "Nächster", "Tag abhaken", "Nächster offen",
        "Heutige Lesung fertig!", "Tag abschließen & zum Plan", "Blättern", "Lesehilfe", "Seitenleiste",
        "App-Sprache", "Übersetzung", "Bibelschrift", "Schriftgröße", "Seitendetails", "Lesehilfe / Marker",
        "Papier", "Format", "Zeilenabstand", "Blätterton", "Ein", "Aus",
        {"Noto Serif (Klassisch)", "Buch (Serife)", "Atkinson (Komfort)"},
        {"Klein", "Mittel", "Groß", "Sehr groß", "Extra groß", "Riesig"},
        {"Normal", "Groß", "Sehr groß"},
        {"Weinrote Linie", "Sanftes Gelb", "Sanfter Bernstein", "Sanftes Grün", "Sanftes Rosa", "Tintenlinie", "Aus"},
        {"Elfenbein", "Weiß", "Sepia", "Nacht"},
        {"Zwei Seiten", "Einzelseite", "Seitenleiste"},
        {"Kompakt", "Komfortabel", "Weit"}
    },
    // 5: Italiano
    {
        "SACRA BIBBIA", "Edizione di Lettura", "CONTINUA LETTURA", "Apri pagina", "Pagina", "Pag.",
        "VERSETTO DEL GIORNO", "INDICE", "Libri e Capitoli", "Antico e Nuovo Testamento", "66 libri",
        "Cerca Versetto", "Concordanza e riferimenti", "Segnalibri", "Passi salvati",
        "salvato", "salvati", "Piano di Lettura", "Bibbia in 1 Anno", "Giorno", "Completato", "In attesa",
        "Piano completato!", "Impostazioni", "Carta, font, guida e lingua", "IMPOSTAZIONI LETTURA",
        "ANTEPRIMA DAL VIVO", "Naviga", "Apri", "Cerca", "Indietro", "Cambia", "Esci",
        "Antico Testamento", "Nuovo Testamento", "Testamento", "SCEGLI CAPITOLO", "capitolo", "capitoli",
        "Concordanza", "Scrivi ricerca", "Vai al versetto", "Filtro", "Tutta la Bibbia", "Salmi", "Vangeli",
        "Nessun versetto trovato per", "Prova parole o riferimenti come \"Gv 3:16\" o \"Sal 23\".",
        "Nessun segnalibro salvato.", "Durante la lettura premi ZL o tocca il segnalibro.",
        "Rimuovi", "Segnalibro", "di 365 giorni", "SETTIMANA", "Prossimo", "Segna giorno", "Prossimo aperto",
        "Lettura del giorno completata!", "Completa giorno e torna al Piano", "Gira pagina", "Guida", "Barra laterale",
        "Lingua app", "Traduzione", "Carattere Bibbia", "Dimensione testo", "Dettagli pagina", "Guida / Evidenziatore",
        "Carta", "Formato", "Interlinea", "Suono pagina", "Attivo", "Spento",
        {"Noto Serif (Classica)", "Libro (Classica)", "Atkinson (Comfort)"},
        {"Piccolo", "Medio", "Grande", "Molto grande", "Extra grande", "Gigante"},
        {"Normale", "Grande", "Molto grande"},
        {"Linea bordeaux", "Giallo tenue", "Ambra tenue", "Verde tenue", "Rosa tenue", "Linea inchiostro", "Spento"},
        {"Avorio", "Bianco", "Seppia", "Notte"},
        {"Due pagine", "Pagina singola", "Barra laterale"},
        {"Compatto", "Confortevole", "Ampio"}
    }
};

// 66 Evangelical Book Names for EN, ES, FR, DE, IT (PT uses native SQLite names)
inline constexpr const char* kBookNames[5][66] = {
    // EN
    {"Genesis","Exodus","Leviticus","Numbers","Deuteronomy","Joshua","Judges","Ruth","1 Samuel","2 Samuel",
     "1 Kings","2 Kings","1 Chronicles","2 Chronicles","Ezra","Nehemiah","Esther","Job","Psalms","Proverbs",
     "Ecclesiastes","Song of Solomon","Isaiah","Jeremiah","Lamentations","Ezekiel","Daniel","Hosea","Joel","Amos",
     "Obadiah","Jonah","Micah","Nahum","Habakkuk","Zephaniah","Haggai","Zechariah","Malachi",
     "Matthew","Mark","Luke","John","Acts","Romans","1 Corinthians","2 Corinthians","Galatians","Ephesians",
     "Philippians","Colossians","1 Thessalonians","2 Thessalonians","1 Timothy","2 Timothy","Titus","Philemon",
     "Hebrews","James","1 Peter","2 Peter","1 John","2 John","3 John","Jude","Revelation"},
    // ES
    {"Génesis","Éxodo","Levítico","Números","Deuteronomio","Josué","Jueces","Rut","1 Samuel","2 Samuel",
     "1 Reyes","2 Reyes","1 Crónicas","2 Crónicas","Esdras","Nehemías","Ester","Job","Salmos","Proverbios",
     "Eclesiastés","Cantares","Isaías","Jeremías","Lamentaciones","Ezequiel","Daniel","Oseas","Joel","Amós",
     "Abdías","Jonás","Miqueas","Nahúm","Habacuc","Sofonías","Hageo","Zacarías","Malaquías",
     "Mateo","Marcos","Lucas","Juan","Hechos","Romanos","1 Corintios","2 Corintios","Gálatas","Efesios",
     "Filipenses","Colosenses","1 Tesalonicenses","2 Tesalonicenses","1 Timoteo","2 Timoteo","Tito","Filemón",
     "Hebreos","Santiago","1 Pedro","2 Pedro","1 Juan","2 Juan","3 Juan","Judas","Apocalipsis"},
    // FR
    {"Genèse","Exode","Lévitique","Nombres","Deutéronome","Josué","Juges","Ruth","1 Samuel","2 Samuel",
     "1 Rois","2 Rois","1 Chroniques","2 Chroniques","Esdras","Néhémie","Esther","Job","Psaumes","Proverbes",
     "Ecclésiaste","Cantique","Ésaïe","Jérémie","Lamentations","Ézéchiel","Daniel","Osée","Joël","Amos",
     "Abdias","Jonas","Michée","Nahum","Habacuc","Sophonie","Aggée","Zacharie","Malachie",
     "Matthieu","Marc","Luc","Jean","Actes","Romains","1 Corinthiens","2 Corinthiens","Galates","Éphésiens",
     "Philippiens","Colossiens","1 Thessaloniciens","2 Thessaloniciens","1 Timothée","2 Timothée","Tite","Philémon",
     "Hébreux","Jacques","1 Pierre","2 Pierre","1 Jean","2 Jean","3 Jean","Jude","Apocalypse"},
    // DE
    {"1. Mose","2. Mose","3. Mose","4. Mose","5. Mose","Josua","Richter","Rut","1. Samuel","2. Samuel",
     "1. Könige","2. Könige","1. Chronik","2. Chronik","Esra","Nehemia","Ester","Hiob","Psalmen","Sprüche",
     "Prediger","Hohelied","Jesaja","Jeremia","Klagelieder","Hesekiel","Daniel","Hosea","Joel","Amos",
     "Obadja","Jona","Micha","Nahum","Habakuk","Zefanja","Haggai","Sacharja","Maleachi",
     "Matthäus","Markus","Lukas","Johannes","Apostelgeschichte","Römer","1. Korinther","2. Korinther","Galater","Epheser",
     "Philipper","Kolosser","1. Thessalonicher","2. Thessalonicher","1. Timotheus","2. Timotheus","Titus","Philemon",
     "Hebräer","Jakobus","1. Petrus","2. Petrus","1. Johannes","2. Johannes","3. Johannes","Judas","Offenbarung"},
    // IT
    {"Genesi","Esodo","Levitico","Numeri","Deuteronomio","Giosuè","Giudici","Rut","1 Samuele","2 Samuele",
     "1 Re","2 Re","1 Cronache","2 Cronache","Esdra","Neemia","Ester","Giobbe","Salmi","Proverbi",
     "Ecclesiaste","Cantico","Isaia","Geremia","Lamentazioni","Ezechiele","Daniele","Osea","Gioele","Amos",
     "Abdia","Giona","Michea","Naum","Abacuc","Sofonia","Aggeo","Zaccaria","Malachia",
     "Matteo","Marco","Luca","Giovanni","Atti","Romani","1 Corinzi","2 Corinzi","Galati","Efesini",
     "Filippesi","Colossesi","1 Tessalonicesi","2 Tessalonicesi","1 Timoteo","2 Timoteo","Tito","Filemone",
     "Ebrei","Giacomo","1 Pietro","2 Pietro","1 Giovanni","2 Giovanni","3 Giovanni","Giuda","Apocalisse"}
};

inline constexpr const char* kPlanSections[LANG_COUNT][12] = {
    {"A Criação e os Patriarcas","O Êxodo e a Lei","Conquista e Juízes","Reino Unido","Reino Dividido e Retorno",
     "Sabedoria e Louvor","Profetas Maiores","Profetas Menores","Os Evangelhos","Igreja Primitiva",
     "Cartas de Paulo","Cartas Gerais e Apocalipse"},
    {"Creation & the Patriarchs","The Exodus & the Law","Conquest & Judges","The United Kingdom","Divided Kingdom & Return",
     "Wisdom & Praise","Major Prophets","Minor Prophets","The Gospels","The Early Church",
     "Paul's Letters","General Letters & Revelation"},
    {"La Creación y los Patriarcas","El Éxodo y la Ley","Conquista y Jueces","El Reino Unido","Reino Dividido y Retorno",
     "Sabiduría y Alabanza","Profetas Mayores","Profetas Menores","Los Evangelios","La Iglesia Primitiva",
     "Cartas de Pablo","Cartas Generales y Apocalipsis"},
    {"La Création et les Patriarches","L'Exode et la Loi","Conquête et Juges","Le Royaume Uni","Royaume Divisé et Retour",
     "Sagesse et Louange","Grands Prophètes","Petits Prophètes","Les Évangiles","L'Église Primitive",
     "Lettres de Paul","Lettres Générales et Apocalypse"},
    {"Schöpfung und Erzväter","Auszug und Gesetz","Landnahme und Richter","Das Vereinte Königreich","Geteiltes Reich und Rückkehr",
     "Weisheit und Lobpreis","Große Propheten","Kleine Propheten","Die Evangelien","Die Urgemeinde",
     "Paulusbriefe","Allgemeine Briefe und Offenbarung"},
    {"La Creazione e i Patriarchi","L'Esodo e la Legge","Conquista e Giudici","Il Regno Unito","Regno Diviso e Ritorno",
     "Sapienza e Lode","Profeti Maggiori","Profeti Minori","I Vangeli","La Chiesa Primitiva",
     "Lettere di Paolo","Lettere Generali e Apocalisse"}
};

inline std::string localizedBookName(int bookId, const std::string& ptName, UiLang lang) {
    if (lang == LANG_PT || bookId < 1 || bookId > 66) return ptName;
    return kBookNames[static_cast<int>(lang) - 1][bookId - 1];
}

inline const UiStrings& uiFor(UiLang lang) {
    int idx = static_cast<int>(lang);
    return kUi[(idx >= 0 && idx < LANG_COUNT) ? idx : 1];
}

}  // namespace hb
