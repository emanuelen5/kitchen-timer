import sys
from pathlib import Path

# programmer.py is run as a script, so it imports its neighbours by their bare
# names, as in `from binary_protocol import ...`. Make them importable for the
# tests too.
sys.path.append(str(Path(__file__).parent))
