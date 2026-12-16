# Regenerating util/oui_table.h:
#  curl -sS -o oui.csv https://standards-oui.ieee.org/oui/oui.csv
#  python3 tools/gen_oui.py oui.csv src/util/oui_table.h