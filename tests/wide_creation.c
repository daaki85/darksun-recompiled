/* The creation panel's index and what it shows for a sheet: a kit when one
 * is chosen (not 0, not FFh "taken back"), else each class. cc -DCREATION_PURE */
#include "../runtime/wide_creation.h"
#include <assert.h>
#include <string.h>

int main(void)
{
    char data[] = "DSC1\nclass 3\ntitle Fighter\ntext Steady.\nneed STR\nend\n"
                  "class 8\ntitle Thief\ntext Sly.\nneed DEX\nend\n"
                  "kit 0 3 2\ntitle Sentinel\ntext Guards.\nneed Fighter\ngives AC\ncosts speed\nend\n"
                  "kit 4 3,8 1\ntitle Shadowblade\ntext Both.\nneed half-elf fighter/thief\ngives x\ncosts y\nend\n";
    assert(creation_index_parse(data, strlen(data)) == 4);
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
    char bad[] = "DSS1\n";
    assert(creation_index_parse(bad, strlen(bad)) == 0 && !creation_find("class 3"));
    return 0;
}
