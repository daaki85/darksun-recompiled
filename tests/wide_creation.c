/* The creation panel's index and what it shows for a sheet: a kit when one
 * is chosen (not 0, not FFh "taken back"), else the combination's entry, else each class. cc -DCREATION_PURE */
#include "../runtime/wide_creation.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(void)
{
    char data[] = "DSC1\nclass 3\ntitle Fighter\ntext Steady.\nneed STR\nend\n"
                  "class 8\ntitle Thief\ntext Sly.\nneed DEX\nend\n"
                  "kit 0 3 2\ntitle Sentinel\ntext Guards.\nneed Fighter\ngives AC\ncosts speed\nend\n"
                  "kit 4 3,8 1\ntitle Shadowblade\ntext Both.\nneed half-elf fighter/thief\ngives x\ncosts y\nend\n"
                  "class 1\ntitle Cleric\ntext Pious.\nneed WIS\nlimits wield\nend\n"
                  "race 5\ntitle Half-giant\ntext Huge.\nscores STR +4\nnotes double hit dice\nclasses Cleric\nend\n"
                  "sphere 3\ntitle Sphere of fire\ntext The flame.\nwield obsidian\nend\n"
                  "discipline 2\ntitle Psychometabolism\ntext Body.\nabout Every character.\nend\n"
                  "multi 1,8\ntitle Cleric/Thief\ntext Both.\nuses Any armour.\nneed DEX, WIS; elf\nend\n";
    assert(creation_index_parse(data, strlen(data)) == 9);
    assert(!strcmp(creation_find("class 1")->limits, "wield") && !creation_find("class 3")->limits);
    assert(creation_race(5) && !strcmp(creation_race(5)->scores, "STR +4") && !strcmp(creation_race(5)->classes, "Cleric"));
    assert(!creation_race(1) && !creation_race(0) && !creation_race(9));
    /* The lists' marks: one bit, 80h the first row */
    assert(creation_sphere(0x20) && !strcmp(creation_sphere(0x20)->wield, "obsidian"));
    assert(!creation_sphere(0) && !creation_sphere(0x40) && !creation_sphere(0x30));
    assert(creation_discipline(0x40) && !strcmp(creation_discipline(0x40)->about, "Every character."));
    assert(!creation_discipline(0x10) && !creation_discipline(0));
    const CreationEntry *e[3];
    uint8_t fighter[3] = {3, 0, 0}, pair[3] = {8, 3, 0}, none[3] = {0, 0, 0};
    assert(creation_subjects(1, fighter, 0, e) == 1 && !strcmp(e[0]->title, "Fighter"));
    assert(creation_subjects(1, fighter, 2, e) == 1 && !strcmp(e[0]->title, "Sentinel") && !strcmp(e[0]->costs, "speed"));
    assert(creation_subjects(1, fighter, 0xff, e) == 1 && !strcmp(e[0]->title, "Fighter"));
    assert(creation_subjects(1, fighter, 0x80 | 2, e) == 1 && !strcmp(e[0]->title, "Sentinel")); /* top bits: not the kit */
    assert(creation_subjects(4, pair, 1, e) == 1 && !strcmp(e[0]->title, "Shadowblade"));     /* classes sorted */
    assert(creation_subjects(4, pair, 0, e) == 2 && !strcmp(e[0]->title, "Fighter") && !strcmp(e[1]->title, "Thief"));
    assert(creation_subjects(2, pair, 1, e) == 2);           /* no such kit for that race: the classes */
    assert(creation_subjects(1, none, 0, e) == 0);
    uint8_t cleric_thief[3] = {8, 1, 0};                     /* several classes, no kit: the combination's own entry */
    assert(creation_subjects(2, cleric_thief, 0, e) == 1 && !strcmp(e[0]->title, "Cleric/Thief")
           && !strcmp(e[0]->uses, "Any armour."));
    /* A sphere binds a cleric's weapons, not a fighter's: only the cleric's picks start over with a new one */
    const CreationEntry *bound[2] = { creation_find("class 3"), creation_find("class 1") };
    assert(!creation_limits(bound, 0) && !creation_limits(bound, 1) && !strcmp(creation_limits(bound, 2), "wield"));
    /* The widened board's stone: edges outside, the board's interior in place,
     * the gaps between filled out and back, never a jump of more than a texel. */
    assert(creation_fold(0, 270, 200, 35, 24) == 0 && creation_fold(269, 270, 200, 35, 24) == 199);
    assert(creation_fold(35 + 100, 270, 200, 35, 24) == 100);
    for (int t = 1; t < 270; t++) {
        int d = creation_fold(t, 270, 200, 35, 24) - creation_fold(t - 1, 270, 200, 35, 24);
        assert(d >= -1 && d <= 1);
    }
    for (int t = 1; t < 480; t++) {
        int d = creation_fold(t, 480, 320, 5, 24) - creation_fold(t - 1, 480, 320, 5, 24);
        assert(d >= -1 && d <= 1);
    }
    for (int t = 1; t < 196; t++) {                 /* the parchment, 90x125 to 144x196 */
        int v = creation_fold(t, 196, 125, 0, 10);
        assert(v >= 0 && v < 125 && abs(v - creation_fold(t - 1, 196, 125, 0, 10)) <= 1);
    }
    /* Every entry of a long index: the multiclass entries once pushed the last spheres and
     * disciplines past a fixed table, and the panel showed the class for them. */
    static char big[16384];
    size_t at = (size_t)snprintf(big, sizeof big, "DSC1\n");
    for (int i = 0; i < 150; i++)
        at += (size_t)snprintf(big + at, sizeof big - at, "multi 1,%d\ntitle M%d\nend\n", i, i);
    at += (size_t)snprintf(big + at, sizeof big - at, "discipline 3\ntitle Telepathy\ntext Mind.\nend\n");
    assert(creation_index_parse(big, at) == 151 && creation_discipline(0x20)
           && !strcmp(creation_discipline(0x20)->title, "Telepathy"));
    /* A screen of its own over the board (VIEW CHARACTER, 11500 at 0,9 320x189) covers it; the
     * board itself, its menus and the pick windows do not. */
    assert(creation_covering(11500, 0, 9, 320, 189));
    assert(!creation_covering(3011, 0, 0, 320, 200) && !creation_covering(19503, 0, 0, 320, 200));
    assert(!creation_covering(3022, 210, 88, 110, 64) && !creation_covering(3021, 53, 9, 214, 182));
    assert(!creation_covering(3090, 72, 26, 176, 148));
    for (unsigned id = 0; id < 20000; id++)
        assert(pick_window(id) == ((id >= 17500 && id <= 17502) || id == 3021 || id == 3090));
    assert(!creation_covering(17500, 65, 41, 189, 117));
        char bad[] = "DSS1\n";
    assert(creation_index_parse(bad, strlen(bad)) == 0 && !creation_find("class 3"));
    return 0;
}
