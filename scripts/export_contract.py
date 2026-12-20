from pathlib import Path
import sys, json

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "bridge"))
from app.models import Snapshot

(ROOT / "contracts/snapshot-v1.schema.json").write_text(
    json.dumps(Snapshot.model_json_schema(), indent=2) + "\n"
)
