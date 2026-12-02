# Map-open heap readings by save

One fresh process per fixture and build, two settled checkpoints. A cell gives **largest free piece / total free bytes / free pieces**, before inventory → after returning to the map. A lone byte count means the whole total was in one piece. One reading means all three values matched at both checkpoints. Region IDs are hexadecimal. Each section gives the pool request measured at both checkpoints in all three columns. The DOSBox pool request comes from the verified game caller and a live 60,016- or 37,616-byte Borland block including metadata.

## Shattered Lands

Every sample used a pool request of 60,000 bytes.

| Save | Region | ds1 | ds1o | DOSBox + OE |
| --- | ---: | ---: | ---: | ---: |
| daughter-freed | 28h | 85,728 | 64,016 | 95,936 |
| doorway-blocked-user | 29h | 85,728 → 86,752 | 65,040 | 95,936/96,944/2 → 96,960 |
| fountain-user | 29h | 86,752 → 87,776 | 65,040 → 66,064 | 96,960 → 96,960/97,968/2 |
| grate-user | 29h | 86,752 | 65,040 | 96,960 |
| legcrusher-fountain-user | 29h | 86,752 | 65,040 → 66,064 | 93,888 → 96,960/97,968/2 |
| mikquetzl-dead | 28h | 85,728 | 64,016 | 95,936 |
| pens-after-arena | 29h | 86,752 | 65,040 | 96,960 |
| pens-after-scar | 29h | 86,752 | 65,040 | 96,960 |
| pens-fire-count4 | 29h | 86,752 | 65,040 | 96,960 |
| pens-kurzak-door | 29h | 86,752 | 65,040 | 96,960 |
| pens-kurzak-door-recomp | 29h | 86,752 | 65,040 | 96,960 |
| pens-new-chest | 29h | 86,752 | 65,040 | 96,960 |
| pens-thornwall-rack | 29h | 86,752 | 65,040 | 96,960 |
| rest-no-call-user | 29h | 86,752 | 65,040 | 96,960 |
| selling-junk-user | 29h | 86,752 | 65,040 | 96,960 |
| semyon-rack-user | 29h | 86,752 | 65,040 | 96,960 |
| sewers-entry | 28h | 85,728 | 64,016 | 95,936 |
| sewers-worshipper | 28h | 85,728 | 64,016 | 95,936 |
| skull-temple-attack | 28h | 85,728 | 64,016 | 95,936 |
| temple-gate | 28h | 85,728 | 64,016 | 95,936 |
| temple-open | 28h | 85,728 | 64,016 | 95,936 |
| temple-saved | 28h | 85,728 | 64,016 | 95,936 |
| trap-user | 29h | 86,752 | 65,040 | 96,960 |
| warren-gate | 28h | 85,728 | 64,016 | 95,936 |

## Wake of the Ravager

Every sample used a pool request of 37,600 bytes.

| Save | Region | ds2 | ds2o | DOSBox + OE |
| --- | ---: | ---: | ---: | ---: |
| ravager-after-ambush | 32h | 114,400 | 82,992 → 84,016 | 69,312 → 69,312/70,320/2 |
| ravager-arslan | 32h | 115,424 → 116,448 | 84,016 | 70,336 |
| ravager-aurumvorax | 32h | 115,424 → 117,472 | 85,040 | 70,336/71,344/2 → 71,360 |
| ravager-fayina | 32h | 115,424 → 116,448 | 85,040 | 70,336 → 70,336/71,344/2 |
| ravager-fayina-key | 32h | 115,424 → 116,448 | 84,016 → 85,040 | 70,336 → 70,336/71,344/2 |
| ravager-oberhan-done | 32h | 116,448/117,040/2 → 118,496 | 85,040/85,632/2 → 87,088 | 71,360/71,952/2 → 72,384/73,392/2 |
| ravager-offices-chest | 32h | 116,448 | 85,040 | 71,360 |
| ravager-roost | 32h | 115,424 → 116,448 | 85,040 | 71,360 |
| ravager-storeroom-done | 32h | 115,424 → 116,448 | 85,040 | 70,336/71,344/2 → 71,360 |
| ravager-templar-offices | 32h | 116,448 | 85,040 | 71,360 |
