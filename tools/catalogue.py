#!/usr/bin/env python3
"""Makes assets/catalogue.json, the list of the scores that the application offers to download.

  git clone --depth 1 https://github.com/NobiDevs/keyframe-library.git <library>
  find <library>/scores -name '*.mxl' | build/measure_scores > measures.jsonl
  python3 -I tools/catalogue.py <library> measures.jsonl assets/catalogue.json

The scores are in the public domain or CC0 (docs/SOURCES.md). Only those that the application reads and draws in full, for two
hands, are kept. The type and the theme come from the titles, the period from the composer, and the level is an estimate:
a linear model of what the hands do, fitted on pieces whose level teachers agree on (ANCHORS), and checked by leaving each
of them out in turn.
"""
import html
import json
import math
import re
import subprocess
import sys
import unicodedata
from collections import Counter

PERIODS = {'r': 'Renaissance', 'b': 'Baroque', 'c': 'Classique', 'o': 'Romantique', 'm': 'Moderne'}

# name in the library: (name in French, birth, death, period)
COMPOSERS = {
    'Johann Sebastian Bach': ('Johann Sebastian Bach', 1685, 1750, 'b'), 'Ludwig van Beethoven': ('Ludwig van Beethoven', 1770, 1827, 'c'),
    'Wolfgang Amadeus Mozart': ('Wolfgang Amadeus Mozart', 1756, 1791, 'c'), 'Frédéric Chopin': ('Frédéric Chopin', 1810, 1849, 'o'),
    'Joseph Haydn': ('Joseph Haydn', 1732, 1809, 'c'), 'George Frideric Handel': ('Georg Friedrich Haendel', 1685, 1759, 'b'),
    'Franz Schubert': ('Franz Schubert', 1797, 1828, 'o'), 'Scott Joplin': ('Scott Joplin', 1868, 1917, 'm'), 'Franz Liszt': ('Franz Liszt', 1811, 1886, 'o'),
    'Pyotr Ilyich Tchaikovsky': ('Piotr Ilitch Tchaïkovski', 1840, 1893, 'o'), 'Carl Czerny': ('Carl Czerny', 1791, 1857, 'c'),
    'Claude Debussy': ('Claude Debussy', 1862, 1918, 'm'), 'Felix Mendelssohn': ('Felix Mendelssohn', 1809, 1847, 'o'), 'Henry Purcell': ('Henry Purcell', 1659, 1695, 'b'),
    'Robert Schumann': ('Robert Schumann', 1810, 1856, 'o'), 'Johann Pachelbel': ('Johann Pachelbel', 1653, 1706, 'b'), 'Edvard Grieg': ('Edvard Grieg', 1843, 1907, 'o'),
    'Erik Satie': ('Erik Satie', 1866, 1925, 'm'), 'Sergei Rachmaninoff': ('Sergueï Rachmaninov', 1873, 1943, 'm'), 'Orlando Gibbons': ('Orlando Gibbons', 1583, 1625, 'r'),
    'Johannes Brahms': ('Johannes Brahms', 1833, 1897, 'o'), 'Antonio Vivaldi': ('Antonio Vivaldi', 1678, 1741, 'b'), 'Domenico Scarlatti': ('Domenico Scarlatti', 1685, 1757, 'b'),
    'Carl Maria von Weber': ('Carl Maria von Weber', 1786, 1826, 'o'), 'Richard Wagner': ('Richard Wagner', 1813, 1883, 'o'),
    'Nikolai Rimsky-Korsakov': ('Nikolaï Rimski-Korsakov', 1844, 1908, 'o'), 'Modest Mussorgsky': ('Modeste Moussorgski', 1839, 1881, 'o'),
    'Alexander Scriabin': ('Alexandre Scriabine', 1872, 1915, 'm'), 'Henry Lemoine': ('Henry Lemoine', 1786, 1854, 'c'), 'Jean-Philippe Rameau': ('Jean-Philippe Rameau', 1683, 1764, 'b'),
    'Friedrich Burgmüller': ('Friedrich Burgmüller', 1806, 1874, 'o'), 'Johann Strauss II': ('Johann Strauss fils', 1825, 1899, 'o'), 'Maurice Ravel': ('Maurice Ravel', 1875, 1937, 'm'),
    'Gustav Holst': ('Gustav Holst', 1874, 1934, 'm'), 'Camille Saint-Saëns': ('Camille Saint-Saëns', 1835, 1921, 'o'), 'Jean-Baptiste Duvernoy': ('Jean-Baptiste Duvernoy', 1802, 1880, 'o'),
    'Enrique Granados': ('Enrique Granados', 1867, 1916, 'm'), 'Charles Gounod': ('Charles Gounod', 1818, 1893, 'o'), 'Edward Elgar': ('Edward Elgar', 1857, 1934, 'm'),
    'Gustav Mahler': ('Gustav Mahler', 1860, 1911, 'o'), 'Isaac Albéniz': ('Isaac Albéniz', 1860, 1909, 'm'), 'Louis Moreau Gottschalk': ('Louis Moreau Gottschalk', 1829, 1869, 'o'),
    'Georg Philipp Telemann': ('Georg Philipp Telemann', 1681, 1767, 'b'), 'Cornelius Gurlitt': ('Cornelius Gurlitt', 1820, 1901, 'o'), 'Jacques Offenbach': ('Jacques Offenbach', 1819, 1880, 'o'),
    'Gioachino Rossini': ('Gioachino Rossini', 1792, 1868, 'o'), 'Charles-Valentin Alkan': ('Charles-Valentin Alkan', 1813, 1888, 'o'), 'Georges Bizet': ('Georges Bizet', 1838, 1875, 'o'),
    'Cécile Chaminade': ('Cécile Chaminade', 1857, 1944, 'm'), 'John Field': ('John Field', 1782, 1837, 'o'), 'Muzio Clementi': ('Muzio Clementi', 1752, 1832, 'c'),
    'Friedrich Kuhlau': ('Friedrich Kuhlau', 1786, 1832, 'c'), 'Mily Balakirev': ('Mili Balakirev', 1837, 1910, 'o'), 'Anton Diabelli': ('Anton Diabelli', 1781, 1858, 'c'),
    'Mikhail Glinka': ('Mikhaïl Glinka', 1804, 1857, 'o'), 'Alexander Borodin': ('Alexandre Borodine', 1833, 1887, 'o'), 'Giuseppe Verdi': ('Giuseppe Verdi', 1813, 1901, 'o'),
    'Antonín Dvořák': ('Antonín Dvořák', 1841, 1904, 'o'), 'Edward MacDowell': ('Edward MacDowell', 1860, 1908, 'o'), 'Giacomo Puccini': ('Giacomo Puccini', 1858, 1924, 'o'),
    'Stephen Heller': ('Stephen Heller', 1813, 1888, 'o'), 'Anatoly Lyadov': ('Anatoli Liadov', 1855, 1914, 'o'), 'Gabriel Fauré': ('Gabriel Fauré', 1845, 1924, 'm'),
    'Johann Nepomuk Hummel': ('Johann Nepomuk Hummel', 1778, 1837, 'c'), 'François Couperin': ('François Couperin', 1668, 1733, 'b'), 'Johann Baptist Cramer': ('Johann Baptist Cramer', 1771, 1858, 'c'),
    'Niccolò Paganini': ('Niccolò Paganini', 1782, 1840, 'o'), 'Ernesto Nazareth': ('Ernesto Nazareth', 1863, 1934, 'm'), 'Antonio Soler': ('Antonio Soler', 1729, 1783, 'c'),
    'Charles-Louis Hanon': ('Charles-Louis Hanon', 1819, 1900, 'o'), 'Emmanuel Chabrier': ('Emmanuel Chabrier', 1841, 1894, 'o'), 'Ignacy Jan Paderewski': ('Ignacy Jan Paderewski', 1860, 1941, 'm'),
    'Louis-Claude Daquin': ('Louis-Claude Daquin', 1694, 1772, 'b'), 'Ferdinand Beyer': ('Ferdinand Beyer', 1803, 1863, 'o'), 'Sigismond Thalberg': ('Sigismund Thalberg', 1812, 1871, 'o'),
    'Arcangelo Corelli': ('Arcangelo Corelli', 1653, 1713, 'b'), 'Louis Köhler': ('Louis Köhler', 1820, 1886, 'o'), 'Francisco Tárrega': ('Francisco Tárrega', 1852, 1909, 'o'),
    'Christian Petzold': ('Christian Petzold', 1677, 1733, 'b'),
}
# Left out: his rights run in Spain until the end of 2026.
NOT_YET = {'Manuel de Falla'}

# The first that matches wins: from the most precise to the least.
# Recent music under an old name, arrangements that belong to a pianist of our time, trials and files whose title was damaged.
UNSUITED = (r"mariage d.amour|spring waltz|angiop|clockwork|rousseau|kassia|horowitz|cziffra|volodos|hamelin|kempff|myra hess|hisaishi|einaudi|yiruma|\btest(ing)?\b|untitled|quiz|"
            r"solos sous|masculinidad|al mundo paz|nighthawks|homage|^(na|misc|page|haydn|mozart)( |$)|\(\d{4,}\)|[ØÙ¹º¤¥]|ã.|\\|variedad|baustelle|improvisieren|table for composing|playlist|piano tutorial|jay chou|hazel nguyen|with a twist")

TYPES = [
    ('Exercices et études', r'\bétude|\betude|\bstud(y|ies)\b|übung|exercis|hanon|school of|elementary|instruction|method|vorschule|enfantines op ?\.?37|klavierschule|velocity|\bsketchbook'),
    ('Ragtime', r'\brag\b|slow drag|\bcakewalk|ragtime|\bentertainer|\bcake ?walk|two-?step|bethena|solace|\brags\b'),
    ('Orchestre et musique de chambre', r'quartet|quintet|\btrio\b|duos?\b|divertiment|simfoni|sym4|concert[oi]|symphon|overture|ouverture|orchestral|brandenburg|quattro stagioni|four seasons|the planets|eine kleine|pictures at an|scheherazade|peer gynt|serenade no|carnival of the animals|water music|fireworks'),
    ('Opéra et ballet', r'opera|\bballet|nutcracker|swan lake|sleeping beauty|carmen|zauberfl|magic flute|figaro|giovanni|lohengrin|tannh|tristan|walküre|walkure|valkyr|meistersinger|parsifal|william tell|guillaume tell|barber|orph|aria\b|traviata|rigoletto|prince igor|faust|hoffmann|freisch|xerxes|serse|rinaldo|dido|contes|\bact\b|king arthur|fairy queen|abdelazer|indes galantes|boris|tsar saltan|bumble'),
    ('Musique sacrée et chorals', r'choral|chorale|hymn|cantata|kantate|mass\b|messe|requiem|messiah|jesus|jesu|lord|\bgod\b|\bgott|\bherr\b|christ|ave maria|ave verum|psalm|passion|oratorio|te deum|gloria|\bamen|holy|thee\b|heil|saviour|panis|wachet auf|magnificat|sancta|krippe|ich (halte|steh|ruf)|nun komm|vater unser|himmel|hallelujah|befiehl|heaven|heavn|saviou?r|easter|angel|zion|redeem|spirit|shepherd|gallia|solomon|samson|emmanuel|salvation|bwv (2[5-9]\d|[34]\d\d|6[0-6]\d|7[0-6]\d)\b'),
    ('Sonates et sonatines', r'sonat'),
    ('Préludes et fugues', r'prelude|prélude|präludi|praelud|fugue|fuga|fughetta|invention|sinfonia|toccata|well-tempered|clavier\b|fantasia and|canon\b|preludio|inven[cz]i|praeambul|solfegg|sinfonia'),
    ('Valses', r'danubio|donau|la plus que lente|waltz|valse|walzer|danube|vals\b'),
    ('Nocturnes et romances', r'nocturn|romance|romanze|berceuse|lullaby|barcarol|cradle|wiegenlied|songs? without words|lieder ohne|consolation|liebestr|serenade|reverie|rêverie|gymnop|gnossi|clair de lune'),
    ('Danses', r'minuet|menuet|mazurk|polonais|polka|danse|dance|tarantel|bourr|gigue|gavott|sarabande|allemande|courante|écossaise|ecossaise|ländler|landler|german|deutsche|tango|malague|sevill|suite|partita|galop|can-?can|bolero|pavan|galliard|galiard|csárdás|czardas|musette|rigaudon|passacagl|habanera|hornpipe|sicilian|piccadilly|bamboula|saraband|folia|gallop|l.andler|tambourin|tanz'),
    ('Marches', r'march|marche|marsch'),
    ('Variations et rondos', r'variation|variazion|\brond[oe]|rondeau|theme and|\bground\b'),
    ('Ballades, scherzos, fantaisies', r'ballade|scherz|fantas|fantais|impromptu|rhapsod|rapsod|legend|légende'),
    ('Chansons et lieder', r'\bsong|lied|chanson|\bair\b|ständchen|standchen|\bode\b|erlk|winterreise|müllerin|noel|noël|carol|schwanengesang|an die musik|o mio babbino|casta diva|donna .e mobile|sehnsucht nach|komm lieber mai|flowers?'),
    ('Pièces de caractère', r'arabesque|corner|kinder|lyric|album|season|mois\b|images|iberia|bagatelle|moments? musica|klavierst|pièces|pieces|morceaux|intermezz|apparition|konzert|gnom|papillon|arietta|arioso|adagio|allegr|andant|burles|capricc|coucou|elise|cheveux de lin|flaxen|jugend|inquiétude|pastorale|courant|salut|asturias|wild rose|woodland|farm|ogives|memories|playful|graziosa|cantabile|canary|premier'),
]
# A name given to an arranger: kept when it is an old one, or when the arranger is a composer of the past.
ARRANGED = re.compile(r'\b(arr|arranged?|arrg|transcri\w*|adapt\w*|realiz\w*)\b', re.I)
OF_THE_PAST = re.compile(r'\b1[5-8]\d\d\b|\b19[0-4]\d\b|liszt|busoni|bach|kullak|siloti|edson', re.I)
HYMN = re.compile(r"\d\d\.\d\d|\b(LM|CM|SM)D?\b|\birr\b")   # the metre of a hymn, which its books print after the name of the tune
THEMES = [
    ('Nuit et rêve', r'nocturn|night|nacht|nuit|moon|mond|clair de lune|berceuse|lullaby|cradle|wiegenlied|dream|traum|träum|rêve|reverie|songe|sleep|star|serenade|ständchen|evening|abend'),
    ('Noël et hiver', r'christmas|noël|noel|\bcarol|nutcracker|winter|snow|sleigh|messiah|holy night|troika|december|january|hark|joy to|come,? all ye|in dulci'),
    ('Nature et animaux', r'spring|printemps|frühling|summer|autumn|seasons|stagioni|storm|tempest|orage|rain|raindrop|butterfl|papillon|swan|cygne|cuckoo|coucou|bird|oiseau|nightingale|rossignol|bumble|bee\b|trout|forelle|water|\beau\b|sea\b|ocean|mer\b|river|danube|flower|fleur|blume|rose|lily|garden|jardin|forest|wald|bois|mountain|snow|wind|vent\b|pastoral|animals|aquarium|wolf|fox|cat\b|dog|hen\b|poule|lark|alouette|aeolian|chasse|hunt|jagd|cloud|nuage|sun\b|soleil|pluie|neige'),
    ('Enfance', r'child|enfant|kinder|jugend|young|jeunes|toy|doll|poup|puppe|petit|little|nursery|twinkle|vous dirai|anna magdalena|kinderszenen'),
    ('Amour et mélancolie', r'love|liebe|amour|romance|romanze|romeo|tristesse|farewell|adieu|elegy|élégie|melanch|mélanc|sad|tears|larmes|lacrim|regret|widmung|valentine|cœur|heart|elise|consolation|longing|sehnsucht'),
    ('Fêtes et danses', r'waltz|valse|walzer|minuet|menuet|mazurk|polonais|polka|dance|danse|tarantel|bourr|gavott|gigue|rag\b|ragtime|galop|can-?can|carnav|carnival|festiv|wedding|hochzeit|bolero|tango|entertainer|hornpipe|ländler|german|cake'),
    ('Contes et théâtre', r'ballet|opera|swan lake|sleeping beauty|nutcracker|peer gynt|mountain king|fairy|fée|magic|zauber|erlk|witch|baba|gnome|elf|elfen|legend|légende|ballade|scheherazade|sorc|dragon|knight|carmen|figaro|valkyr|walk|valkür|puck|midsummer|danse macabre|william tell|saltan|bumble'),
    ('Solennel et sacré', r'choral|hymn|jesus|jesu|lord|\bgod\b|gott|christ|ave |requiem|mass\b|cantata|passion|messiah|funeral|marche funèbre|trauer|pomp|halleluj|te deum|cathédrale|cathedral|prayer|gebet|angel|ange|holy|panis'),
    ('Voyages', r'spanish|espagn|españ|iberia|hungar|hongr|ungar|russian|russe|arab|chinese|chinois|turk|turc|turca|ital|venet|venez|gondol|norweg|scottish|écoss|ecoss|polish|english|france|french|paris|rhapsod|pagod|orient|asia|persian|bohem|slav|cuba|brazil|argentin|andalu|granada|sevill|asturias|cádiz|cadiz|malag|pictures at|kiev|london|new world|années de pèl|pèlerinage'),
]

# Pieces whose level teachers agree on, from 1 (first year) to 5 (concert): the patterns are looked for in the title.
ANCHORS = [
    (1.0, r'Beyer', 'Ferdinand Beyer'), (1.6, r'op\.? ?176|Op\.176|École primaire', 'Jean-Baptiste Duvernoy'), (1.9, r'Op\.? ?37', 'Henry Lemoine'),
    (1.7, r'Op\.?599', 'Carl Czerny'), (2.1, r'Op\.? ?100', 'Friedrich Burgmüller'), (1.9, r'Anhang 11[4-9]|Anh\. ?11[4-9]', 'Johann Sebastian Bach'), (2.0, r'Album für die Jugend', 'Robert Schumann'),
    (2.4, r'Sonatin', 'Muzio Clementi'), (2.4, r'Sonatin', 'Friedrich Kuhlau'), (2.2, r'Gymnop', 'Erik Satie'), (2.3, r'Gnossi', 'Erik Satie'), (2.8, r'Invention', 'Johann Sebastian Bach'),
    (2.6, r'Für Elise', 'Ludwig van Beethoven'), (2.9, r'Op\.? ?28 No\.? ?(4|6|7|20)\b', 'Frédéric Chopin'), (2.8, r'Waltz in A minor B', 'Frédéric Chopin'), (2.1, r'K\.? ?[1-6]\b', 'Wolfgang Amadeus Mozart'),
    (3.4, r'Nocturne', 'Frédéric Chopin'), (3.3, r'No\.16 K\.545', 'Wolfgang Amadeus Mozart'), (3.4, r'Clair de lune|Suite bergamasque', 'Claude Debussy'), (3.2, r'Arabesque', 'Claude Debussy'),
    (3.5, r'Fugue', 'Johann Sebastian Bach'), (3.7, r'Rag\b', 'Scott Joplin'), (3.5, r'Songs? Without Words|Lieder ohne', 'Felix Mendelssohn'), (3.7, r'Waltzes Op\.(64|34|42)', 'Frédéric Chopin'),
    (4.2, r'Fantaisie-impromptu', 'Frédéric Chopin'), (4.2, r'Ballade|Scherzo', 'Frédéric Chopin'), (4.6, r'[ÉE]tudes? Op\.?\s?(10|25)', 'Frédéric Chopin'), (4.4, r'Polonaise Op|Polonaises Op', 'Frédéric Chopin'),
    (4.8, r'Campanella|Paganini|Transcendent|transcendante|Mazeppa', 'Franz Liszt'), (4.7, r'Rhapsod', 'Franz Liszt'), (4.4, r'Prelude', 'Sergei Rachmaninoff'), (4.8, r'Gaspard|Jeux d|Tombeau', 'Maurice Ravel'),
    (4.0, r'Sonata No\.(21|23|29|32)', 'Ludwig van Beethoven'), (4.6, r'[ÉE]tude', 'Charles-Valentin Alkan'),
]

NOTES = {'C': 'do', 'D': 'ré', 'E': 'mi', 'F': 'fa', 'G': 'sol', 'A': 'la', 'B': 'si'}
WORDS = [
    (r'\bPreludes? and Fugues?\b', 'Prélude et fugue'), (r'\bToccata and Fugue\b', 'Toccata et fugue'), (r'\bString Quartet\b', 'Quatuor à cordes'), (r'\bPrelude\b', 'Prélude'), (r'\bPreludes\b', 'Préludes'), (r'\bWaltz\b', 'Valse'), (r'\bWaltzes\b', 'Valses'), (r'\bMinuet\b', 'Menuet'), (r'\bMinuets\b', 'Menuets'),
    (r'\bPiano Sonata\b', 'Sonate pour piano'), (r'\bPiano Sonatas\b', 'Sonates pour piano'), (r'\bKeyboard Sonata\b', 'Sonate pour clavier'), (r'\bViolin Sonata\b', 'Sonate pour violon'),
    (r'\bPiano Concerto\b', 'Concerto pour piano'), (r'\bViolin Concerto\b', 'Concerto pour violon'), (r'\bSymphony\b', 'Symphonie'), (r'\bEtude\b', 'Étude'), (r'\bEtudes\b', 'Études'),
    (r'\bPieces\b', 'Pièces'), (r'\bPiece\b', 'Pièce'), (r'\bThe Nutcracker\b', 'Casse-noisette'), (r'\bSwan Lake\b', 'Le Lac des cygnes'), (r'\bThe Sleeping Beauty\b', 'La Belle au bois dormant'),
    (r'\bPictures at an Exhibition\b', 'Tableaux d’une exposition'), (r'\bWell-Tempered Clavier\b', 'Clavier bien tempéré'), (r'\bGoldberg Variations\b', 'Variations Goldberg'),
    (r'\bLe quattro stagioni\b', 'Les Quatre Saisons'), (r'\bThe Four Seasons\b', 'Les Quatre Saisons'), (r'\bIn The Hall of The Mountain King\b', 'Dans l’antre du roi de la montagne'),
    (r"\bAnitra's Dance\b", 'Danse d’Anitra'), (r'\bNotebooks? for Anna Magdalena Bach\b', 'Petit livre d’Anna Magdalena Bach'), (r'\bAlbum für die Jugend\b', 'Album pour la jeunesse'),
    (r'\bSongs without Words\b', 'Romances sans paroles'), (r'\bLieder ohne Worte\b', 'Romances sans paroles'), (r'\bCanon and Gigue\b', 'Canon et gigue'), (r'\bThe Magic Flute\b', 'La Flûte enchantée'),
    (r'\bDie Zauberflöte\b', 'La Flûte enchantée'), (r'\bHungarian Dances\b', 'Danses hongroises'), (r'\bHungarian Dance\b', 'Danse hongroise'), (r'\bHungarian Rhapsody\b', 'Rhapsodie hongroise'),
    (r'\bFuneral March\b', 'Marche funèbre'), (r'\bWedding March\b', 'Marche nuptiale'), (r'\bTurkish March\b', 'Marche turque'), (r'\bThe Planets\b', 'Les Planètes'), (r'\bFlight of the Bumblebee\b', 'Le Vol du bourdon'),
    (r'\bFrench Suite\b', 'Suite française'), (r'\bEnglish Suite\b', 'Suite anglaise'), (r'\bAir on the G String\b', 'Air sur la corde de sol'), (r'\bOde to Joy\b', 'Ode à la joie'),
    (r'\bThe Barber of Seville\b', 'Le Barbier de Séville'), (r'\bCarnival of the Animals\b', 'Le Carnaval des animaux'), (r'\bBallade No\b', 'Ballade No'), (r'\bGermans? Dances\b', 'Danses allemandes'),
    (r'\bSketchbook\b', 'Carnet'), (r'\bElementary Studies\b', 'Études élémentaires'), (r'\bThe London\b', 'Le', ), (r'\(ballet\) ?', ''), (r'\bBWV Anhang\b', 'BWV Anh.'),
]


def french(title):
    """The title in French where it is made of common words: the key, the genre, the number."""
    def key(m):
        alter = {'sharp': ' dièse', '♯': ' dièse', '#': ' dièse', 'flat': ' bémol', '♭': ' bémol', None: ''}[m[2].lower() if m[2] else None]
        return f"en {NOTES[m[1].upper()]}{alter} {'mineur' if m[3].lower().startswith('min') else 'majeur'}"
    if title.isupper():
        title = title.title()
    out = re.sub(r"\bin ([A-G])[ -]?(sharp|flat|♯|♭|#)? ?(major|minor|min\.|maj\.)(?=\W|$)", key, title, flags=re.I)
    for pattern, word in WORDS:
        out = re.sub(pattern, word, out)
    out = re.sub(r'\bNo\.? ?(?=\d)', 'n° ', out)
    out = re.sub(r'\bNos\.? ?(?=\d)', 'nᵒˢ ', out)
    out = re.sub(r'\bOp\.? ?(?=\d)|\bop\.? ?(?=\d)', 'op. ', out)
    out = re.sub(r'\b(BWV|HWV|WoO|Hob\.|RV)\.? ?(?=\d)', r'\1 ', out)
    out = re.sub(r'\b(K|D|L|S|B|P)\.(?=\d)', r'\1. ', out)
    # "Preludes Op.28 — Op. 28 No. 4": the second part says it all again.
    parts = out.split(' — ')
    if len(parts) == 2:
        opus = re.search(r'op\. \d+', parts[1])
        if opus and opus[0] in parts[0]:
            out = f"{parts[0]}, {parts[1].replace(opus[0], '').strip(' ,-')}".rstrip(', ')
    out = re.sub(r'(n° \d+), \1\b', r'\1', out)
    out = re.sub(r"(?i)(?<!Variation)(?:,| —)? \(?\bfrom (?!alabama|a midsummer|saint|'little)(?:the )?[^—]*$", '', out)       # the collection, that the title already names
    out = re.sub(r'\s+', ' ', out).strip(' .,-')
    return out[:1].upper() + out[1:]


def plain(text):
    return ''.join(c for c in unicodedata.normalize('NFD', text.lower()) if c.isalnum())


def features(m):
    return [1, math.log(m['rate']), math.log(m['rate50']), min(m['span'], 16) / 12, math.log(1 + m['jump']), m['size'] / 4, m['together'], m['black'], math.log(m['notes']) / 5]


def solve(rows, wanted, ridge=.6):
    """Least squares, kept small by `ridge`, by Gauss's elimination: nothing to install."""
    n = len(rows[0])
    a = [[sum(r[i] * r[j] for r in rows) + (ridge if i == j and i else 0) for j in range(n)] + [sum(r[i] * w for r, w in zip(rows, wanted))] for i in range(n)]
    for i in range(n):
        pivot = max(range(i, n), key=lambda k: abs(a[k][i]))
        a[i], a[pivot] = a[pivot], a[i]
        for k in range(n):
            if k != i:
                f = a[k][i] / a[i][i]
                a[k] = [x - f * y for x, y in zip(a[k], a[i])]
    return [a[i][n] / a[i][i] for i in range(n)]


def main(library, measures, output):
    index = json.load(open(f'{library}/index.json', encoding='utf-8'))
    commit = subprocess.run(['git', '-C', library, 'rev-parse', 'HEAD'], capture_output=True, text=True, check=True).stdout.strip()
    measured = {}
    for line in open(measures, encoding='utf-8'):
        m = json.loads(line)
        measured[re.search(r'([^/]+)\.mxl$', m['file'])[1]] = m

    refused = Counter()
    kept = []
    for p in index['pieces']:
        m = measured.get(p['id'])
        why = ('not measured' if not m else 'unreadable' if 'error' in m else 'rights' if p['composer'] in NOT_YET else 'more than two staves' if m['staves'] > 2
               else 'unsuited' if re.search(UNSUITED, p['title'] + ' ' + p['subtitle'], re.I) or re.search(UNSUITED, m['named'], re.I) else 'recent arranger' if ARRANGED.search(m['named']) and not OF_THE_PAST.search(m['named'].rsplit(' / ', 1)[1]) and not HYMN.search(m['named']) else 'one hand' if m['left'] < 8 or m['notes'] - m['left'] < 8 else 'not drawn in full' if m['drawn'] < 1 else 'a scrap' if m['bars'] < 8 else None)
        if why:
            refused[why] += 1
        else:
            kept.append((p, m))

    # The level.
    anchors = []
    for p, m in kept:
        for level, pattern, composer in ANCHORS:
            if p['composer'] == composer and re.search(pattern, p['title'], re.I):
                anchors.append((features(m), level, p['title'], (level, pattern)))
                break
    errors = []
    for group in {a[3] for a in anchors}:      # a whole group is left out: its pieces look like one another
        rest = [a for a in anchors if a[3] != group]
        w = solve([a[0] for a in rest], [a[1] for a in rest])
        errors += [(sum(x * y for x, y in zip(w, a[0])) - a[1], a[2]) for a in anchors if a[3] == group]
    weights = solve([a[0] for a in anchors], [a[1] for a in anchors])

    # The model draws everybody towards the middle: the levels are spread again as wide as those of the teachers.
    mean = sum(a[1] for a in anchors) / len(anchors)
    raw = [sum(x * y for x, y in zip(weights, a[0])) for a in anchors]
    spread = math.sqrt(sum((a[1] - mean) ** 2 for a in anchors) / sum((r - mean) ** 2 for r in raw))

    names = sorted({('Christian Petzold' if re.search(r'Anh\w*\.? ?11[45]', p['title']) else p['composer']) for p, _ in kept}, key=lambda n: (COMPOSERS[n][1], n))
    types, themes = [t for t, _ in TYPES] + ['Autres pièces'], [t for t, _ in THEMES]
    pieces = []
    for p, m in kept:
        composer = 'Christian Petzold' if re.search(r'Anh\w*\.? ?11[45]', p['title']) else p['composer']
        own = html.unescape(m['named'].rsplit(' / ', 1)[0]).strip(' .')
        if own == 'Sans titre' or 'http' in own or re.search(r'untitled|titre|score|\.mus', own, re.I):
            own = ''
        text = ' '.join([p['title'], p['subtitle'], own])
        # The title of the library names the work, the file often names the part of it: both tell the type, the work first.
        kind = next((i for i, (_, r) in enumerate(TYPES) if re.search(r, p['title'], re.I)), None)
        if kind is None:
            kind = next((i for i, (_, r) in enumerate(TYPES) if re.search(r, own, re.I)), len(types) - 1)
        if composer == 'Scott Joplin' and types[kind] not in ('Opéra et ballet', 'Valses', 'Marches'):
            kind = types.index('Ragtime')
        if HYMN.search(own):
            kind = types.index('Musique sacrée et chorals')
        title = french(p['title'])
        known = plain(p['title']) + plain(title) + plain(composer)
        level = mean + spread * (sum(x * y for x, y in zip(weights, features(m))) - mean)
        entry = {'i': p['id'], 't': title, 'c': names.index(composer), 'k': kind, 'l': max(1, min(5, round(level))), 'b': m['bars'], 's': m['seconds'], 'z': p['bytes'],
                 'v': round(p['rank'], 1)}
        if own and plain(own) not in known and len(own) < 90:
            entry['u'] = own if not re.fullmatch(r'(?i)title|untitled.*|composition|score', own) else ''
            if not entry['u']:
                del entry['u']
        if plain(title) != plain(p['title']):
            entry['o'] = p['title']
        found = [i for i, (_, r) in enumerate(THEMES) if re.search(r, text, re.I)]
        if HYMN.search(own) and 7 not in found:
            found.append(7)
        if found:
            entry['h'] = found
        pieces.append(entry)
    pieces.sort(key=lambda e: -e['v'])

    catalogue = {'source': 'https://github.com/NobiDevs/keyframe-library', 'commit': commit, 'periods': PERIODS, 'types': types, 'themes': themes,
                 'levels': ['Débutant', 'Facile', 'Intermédiaire', 'Avancé', 'Virtuose'],
                 'composers': [dict(zip(('n', 'b', 'd', 'p'), COMPOSERS[n])) for n in names], 'pieces': pieces}
    with open(output, 'w', encoding='utf-8') as f:
        head = {k: v for k, v in catalogue.items() if k != 'pieces'}
        f.write(json.dumps(head, ensure_ascii=False)[:-1] + ',"pieces":[\n' + ',\n'.join(json.dumps(e, ensure_ascii=False, separators=(',', ':')) for e in pieces) + '\n]}\n')

    print(f"{len(pieces)} scores kept, left out: {dict(refused)}")
    off = sorted(abs(e) for e, _ in errors)
    print(f"level: {len(anchors)} pieces in {len({a[3] for a in anchors})} groups; when their group is left out: mean error {sum(off) / len(off):.2f}, "
          f"within one level {sum(e <= 1 for e in off) / len(off):.0%}")
    print(f'spread {spread:.2f}')
    print('levels', sorted(Counter(e['l'] for e in pieces).items()))
    print('types', Counter(types[e['k']] for e in pieces).most_common())
    print('themes', Counter(themes[t] for e in pieces for t in e.get('h', [])).most_common())


if __name__ == '__main__':
    main(*sys.argv[1:])
