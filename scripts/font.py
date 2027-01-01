# Génère font.h (police embarquée : aucun fichier externe à copier sur la console)
import sys
d = open(sys.argv[1], "rb").read()
open(sys.argv[2], "w").write("static const unsigned char font_data[]={" + ",".join(map(str, d)) + "};\nstatic const int font_size=%d;\n" % len(d))
