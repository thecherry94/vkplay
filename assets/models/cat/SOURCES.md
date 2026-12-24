# The cat: where everything comes from

Shape, coat, eyes, skeleton and movements are calculated by `tools/cat/main.cpp`; nothing was modelled after, or taken from, anybody's file.
When which paw comes down follows measurements of walking cats: Gálvez-López, Maes and Abourachid, *The search for stability on narrow
supports*, Zoology 114, 2011. Make it again, together with the yard in which it is tested (`../yard`):

    build/linux-release/make_cat assets/models/cat assets/models/yard

The committed files come from GCC in the Linux container; the test `cat_is_what_is_written` compares them.
