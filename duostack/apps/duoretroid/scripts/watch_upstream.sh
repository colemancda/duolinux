#!/usr/bin/env bash
# DuoRetroid Recompiled Ports — Upstream Release Drift Watcher & recomp.fyi Scanner
# Checks pinned tags in ports/*/upstream.lock against GitHub Releases API, and optionally
# scans https://recomp.fyi/feed.xml + .recomp.json (https://recomp.fyi/schema/v1.json)
# to discover new Linux-ARM64 static recompilation releases.
# Exit codes: 0 = up-to-date, 2 = upstream update available, 1 = error
#
# NOTE (r36s latest-tag quirk):
#   On manuelpllull/nfsu2-recompiled-r36s, GitHub's /releases/latest may point to a
#   skeleton "pr6" release zip that contains NO ARM64 binaries. This watcher inspects
#   /releases (all releases + asset sizes) and flags skeleton releases cleanly instead
#   of suggesting a broken downgrade/upgrade!

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PORTS_DIR="${PORTS_DIR:-$(cd "$SCRIPT_DIR/.." && pwd)/ports}"
JSON_OUT=0
SCAN_RECOMP_FYI=0
RECOMP_FYI_ARM64_ONLY=0
RECOMP_FYI_LIMIT=25

for arg in "$@"; do
    case "$arg" in
        --json) JSON_OUT=1 ;;
        --recomp-fyi) SCAN_RECOMP_FYI=1 ;;
        --recomp-fyi-arm64) SCAN_RECOMP_FYI=1; RECOMP_FYI_ARM64_ONLY=1 ;;
        --recomp-fyi-limit=*) RECOMP_FYI_LIMIT="${arg#*=}" ;;
        --ports-dir=*) PORTS_DIR="${arg#*=}" ;;
        -h|--help)
            echo "Usage: $0 [--json] [--ports-dir=PATH] [--recomp-fyi] [--recomp-fyi-arm64] [--recomp-fyi-limit=N]"
            exit 0
            ;;
        *)
            echo "Unknown argument: $arg" >&2
            exit 1
            ;;
    esac
done

if ! command -v curl >/dev/null 2>&1 || ! command -v python3 >/dev/null 2>&1; then
    echo "ERROR: curl and python3 are required." >&2
    exit 1
fi

python3 - "$PORTS_DIR" "$JSON_OUT" "$SCAN_RECOMP_FYI" "$RECOMP_FYI_ARM64_ONLY" "$RECOMP_FYI_LIMIT" <<'PY'
import glob
import json
import os
import re
import sys
import urllib.error
import urllib.request
import xml.etree.ElementTree as ET

ports_dir = sys.argv[1]
json_out = sys.argv[2] == "1"
scan_recomp_fyi = sys.argv[3] == "1"
recomp_fyi_arm64_only = sys.argv[4] == "1"
recomp_fyi_limit = int(sys.argv[5])

# Curated N64Recomp / Linux-ARM64 official release catalog tracked alongside local locks
KNOWN_ARM64_RECOMPS = [
    {
        "slug": "starfox64recomp",
        "game": "Star Fox 64",
        "system": "N64",
        "repo": "sonicdcer/Starfox64Recomp",
        "asset_regex": r"Linux-ARM64.*\.(zip|tar\.gz|tar\.xz|AppImage)$",
        "renderer": "RT64 (Vulkan)",
    },
    {
        "slug": "banjorecomp",
        "game": "Banjo-Kazooie",
        "system": "N64",
        "repo": "BanjoRecomp/BanjoRecomp",
        "asset_regex": r"Linux-ARM64.*\.(zip|tar\.gz|tar\.xz|AppImage)$",
        "renderer": "RT64 (Vulkan)",
    },
    {
        "slug": "zelda64recomp",
        "game": "The Legend of Zelda: Majora's Mask",
        "system": "N64",
        "repo": "Zelda64Recomp/Zelda64Recomp",
        "asset_regex": r"Linux-ARM64.*\.(zip|tar\.gz|tar\.xz|AppImage)$",
        "renderer": "RT64 (Vulkan)",
    },
]

lock_files = sorted(glob.glob(os.path.join(ports_dir, "*", "upstream.lock")))
if not lock_files and not scan_recomp_fyi:
    print(f"ERROR: No upstream.lock files found under {ports_dir}", file=sys.stderr)
    sys.exit(1)

def parse_lock(path):
    data = {}
    with open(path, "r", encoding="utf-8") as f:
        for raw in f:
            line = raw.strip()
            if not line or line.startswith("#") or "=" not in line:
                continue
            k, v = line.split("=", 1)
            data[k.strip()] = v.strip()
    return data

def http_get_text(url, accept="application/json"):
    req = urllib.request.Request(
        url,
        headers={
            "Accept": accept,
            "User-Agent": "DuoRetroid-UpstreamWatcher/1.1",
        },
    )
    if "api.github.com" in url:
        token = os.environ.get("GITHUB_TOKEN") or os.environ.get("GH_TOKEN")
        if token:
            req.add_header("Authorization", f"Bearer {token}")
    with urllib.request.urlopen(req, timeout=15) as resp:
        return resp.read().decode("utf-8", errors="replace")

def gh_get(url):
    return json.loads(http_get_text(url, accept="application/vnd.github+json"))

def fetch_recomp_json(repo):
    """Fetch optional root .recomp.json (https://recomp.fyi/schema/v1.json) from a GitHub repo."""
    for branch in ("main", "master"):
        try:
            raw = http_get_text(
                f"https://raw.githubusercontent.com/{repo}/{branch}/.recomp.json",
                accept="application/json",
            )
            data = json.loads(raw)
            if isinstance(data, dict) and data.get("game"):
                return data
        except Exception:
            continue
    return None

def scan_recomp_fyi_feed(limit, arm64_only):
    """Parse https://recomp.fyi/feed.xml (Atom) and enrich Linux-capable projects."""
    xml_text = http_get_text("https://recomp.fyi/feed.xml", accept="application/atom+xml,application/xml")
    root = ET.fromstring(xml_text)
    ns = {"atom": "http://www.w3.org/2005/Atom"}
    discovered = []
    for entry in root.findall("atom:entry", ns)[:limit]:
        title = (entry.findtext("atom:title", default="", namespaces=ns) or "").strip()
        updated = (entry.findtext("atom:updated", default="", namespaces=ns) or "").strip()
        content = (entry.findtext("atom:content", default="", namespaces=ns) or "")
        cats = [c.attrib.get("term", "") for c in entry.findall("atom:category", ns)]
        repo_url = ""
        for link in entry.findall("atom:link", ns):
            if link.attrib.get("rel") == "related":
                repo_url = link.attrib.get("href", "")
                break
        m_repo = re.match(r"^https?://github\.com/([^/]+/[^/#?]+)", repo_url)
        repo = m_repo.group(1).rstrip("/") if m_repo else None
        status_m = re.search(r"Status:\s*([^<\n]+)", content)
        runs_on_m = re.search(r"Runs on:\s*([^<\n]+)", content)
        rel_m = re.search(r"Latest release:\s*([^<\n]+)", content)
        builds_m = re.search(r"Latest release has builds for:\s*([^<\n]+)", content)

        runs_on = [x.strip() for x in (runs_on_m.group(1).split(",") if runs_on_m else []) if x.strip()]
        has_linux = any("linux" in r.lower() for r in runs_on)
        item = {
            "title": title,
            "updated": updated,
            "categories": cats,
            "repo": repo,
            "status": status_m.group(1).strip() if status_m else "unknown",
            "runs_on": runs_on,
            "latest_release": rel_m.group(1).strip() if rel_m else None,
            "release_builds_for": builds_m.group(1).strip() if builds_m else None,
            "arm64_linux_assets": [],
            "recomp_json_schema": None,
        }
        if repo and has_linux:
            meta = fetch_recomp_json(repo)
            if meta:
                item["recomp_json_schema"] = meta.get("$schema")
                item["targets"] = meta.get("targets", runs_on)
            try:
                rel = gh_get(f"https://api.github.com/repos/{repo}/releases/latest")
                for a in rel.get("assets", []):
                    nm = a.get("name", "")
                    low = nm.lower()
                    if ("arm64" in low or "aarch64" in low) and ("linux" in low or low.endswith(".appimage") or low.endswith(".tar.gz")):
                        item["arm64_linux_assets"].append({
                            "name": nm,
                            "size": a.get("size", 0),
                            "url": a.get("browser_download_url", ""),
                        })
            except Exception:
                pass
        if arm64_only and not item["arm64_linux_assets"]:
            continue
        discovered.append(item)
    return discovered

results = []
drift_found = False
had_error = False

for lf in lock_files:
    cfg = parse_lock(lf)
    slug = cfg.get("port_slug") or os.path.basename(os.path.dirname(lf))
    checks = []
    if cfg.get("r36s_repo") and cfg.get("r36s_tag"):
        checks.append(("r36s", cfg["r36s_repo"], cfg["r36s_tag"], True, None))
    if cfg.get("android_repo") and cfg.get("android_tag"):
        checks.append(("android", cfg["android_repo"], cfg["android_tag"], False, None))
    if cfg.get("github_repo") and cfg.get("github_tag"):
        checks.append(("linux-arm64", cfg["github_repo"], cfg["github_tag"], False, cfg.get("arm64_asset_regex")))

    for kind, repo, pinned, check_binary_assets, arm64_regex in checks:
        entry = {
            "port": slug,
            "kind": kind,
            "repo": repo,
            "pinned": pinned,
            "latest_tag": None,
            "best_binary_tag": None,
            "arm64_asset": None,
            "status": "ok",
            "notes": [],
        }
        try:
            releases = gh_get(f"https://api.github.com/repos/{repo}/releases?per_page=15")
            latest = None
            try:
                latest = gh_get(f"https://api.github.com/repos/{repo}/releases/latest")
            except urllib.error.HTTPError:
                latest = releases[0] if releases else None

            latest_tag = (latest or {}).get("tag_name")
            entry["latest_tag"] = latest_tag

            if check_binary_assets:
                latest_assets = (latest or {}).get("assets", [])
                latest_max_sz = max((a.get("size", 0) for a in latest_assets), default=0)
                if latest_tag and latest_max_sz < 10 * 1024 * 1024:
                    entry["notes"].append(
                        f"QUIRK: GitHub latest tag '{latest_tag}' has max asset {latest_max_sz} B (<10 MiB, skeleton/no binaries) — ignored as broken latest!"
                    )
                best_bin_tag = None
                for rel in releases:
                    if rel.get("draft"):
                        continue
                    assets = rel.get("assets", [])
                    has_real_zip = any(
                        a.get("name", "").lower().endswith(".zip") and a.get("size", 0) >= 20 * 1024 * 1024
                        for a in assets
                    )
                    if has_real_zip:
                        best_bin_tag = rel.get("tag_name")
                        break
                entry["best_binary_tag"] = best_bin_tag or pinned
                if best_bin_tag and best_bin_tag != pinned:
                    entry["status"] = "update_available"
                    drift_found = True
                else:
                    entry["status"] = "up_to_date"
            elif arm64_regex:
                pat = re.compile(arm64_regex, re.IGNORECASE)
                best_arm64_tag = None
                for rel in releases:
                    if rel.get("draft"):
                        continue
                    for a in rel.get("assets", []):
                        if pat.search(a.get("name", "")):
                            best_arm64_tag = rel.get("tag_name")
                            entry["arm64_asset"] = {
                                "name": a.get("name"),
                                "size": a.get("size", 0),
                                "url": a.get("browser_download_url", ""),
                            }
                            break
                    if best_arm64_tag:
                        break
                entry["best_binary_tag"] = best_arm64_tag or latest_tag
                if best_arm64_tag and best_arm64_tag != pinned:
                    entry["status"] = "update_available"
                    drift_found = True
                else:
                    entry["status"] = "up_to_date"
            else:
                entry["best_binary_tag"] = latest_tag
                if latest_tag and latest_tag != pinned:
                    entry["status"] = "update_available"
                    drift_found = True
                else:
                    entry["status"] = "up_to_date"
        except Exception as exc:
            entry["status"] = "error"
            entry["notes"].append(str(exc))
            had_error = True
        results.append(entry)

recomp_fyi_entries = []
known_arm64_status = []
if scan_recomp_fyi:
    try:
        recomp_fyi_entries = scan_recomp_fyi_feed(recomp_fyi_limit, recomp_fyi_arm64_only)
    except Exception as exc:
        had_error = True
        recomp_fyi_entries = [{"error": str(exc)}]
    for k in KNOWN_ARM64_RECOMPS:
        row = dict(k)
        try:
            rel = gh_get(f"https://api.github.com/repos/{k['repo']}/releases/latest")
            row["latest_tag"] = rel.get("tag_name")
            pat = re.compile(k["asset_regex"], re.IGNORECASE)
            matches = [
                {"name": a["name"], "size": a.get("size", 0), "url": a.get("browser_download_url", "")}
                for a in rel.get("assets", [])
                if pat.search(a.get("name", ""))
            ]
            row["arm64_assets"] = matches
        except Exception as exc:
            row["error"] = str(exc)
        known_arm64_status.append(row)

if json_out:
    payload = {"results": results, "drift": drift_found}
    if scan_recomp_fyi:
        payload["known_arm64_recomps"] = known_arm64_status
        payload["recomp_fyi_feed"] = recomp_fyi_entries
    print(json.dumps(payload, indent=2))
else:
    for r in results:
        tag_cmp = r["best_binary_tag"] or r["latest_tag"] or "?"
        print(f"[{r['status'].upper():16}] {r['port']}/{r['kind']} ({r['repo']}): pinned={r['pinned']} target={tag_cmp} github_latest={r['latest_tag']}")
        for note in r["notes"]:
            print(f"    -> {note}")
    if scan_recomp_fyi:
        print("\n=== Curated Official Linux-ARM64 Recomp Ports (RT64/Vulkan) ===")
        for k in known_arm64_status:
            assets_s = ", ".join(f"{a['name']} ({a['size']//1024//1024} MiB)" for a in k.get("arm64_assets", [])) or "none"
            print(f"  [ARM64-READY] {k['slug']} ({k['repo']} @ {k.get('latest_tag', '?')}): {assets_s}")
        print("\n=== recomp.fyi Live Feed Scan ===")
        for e in recomp_fyi_entries:
            if "error" in e:
                print(f"  [ERROR] {e['error']}")
                continue
            a64 = len(e.get("arm64_linux_assets", []))
            runs = ", ".join(e.get("runs_on", [])) or "?"
            print(f"  [{e['status']:11}] {e['title']} ({e.get('repo') or 'no-gh'}) | runs={runs} | rel={e.get('latest_release') or '-'} | arm64_assets={a64}")

if had_error:
    sys.exit(1)
sys.exit(2 if drift_found else 0)
PY
