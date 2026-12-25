#!/usr/bin/env python3
"""Tai nhac tu YouTube ve laptop va doi sang WAV cho Rubi.

Cai dat (chi lam 1 lan, Python 3.9+):
    py -m pip install -U yt-dlp imageio-ffmpeg
    (imageio-ffmpeg da kem san ffmpeg, khong can cai ffmpeg rieng)

Cach dung:
    py tai_nhac.py                      # dan link YouTube vao, Enter. Dan nhieu link cach nhau bang dau cach cung duoc.
    py tai_nhac.py LINK1 LINK2          # tai luon cac link nay roi thoat
    py tai_nhac.py --file bai.mp3 bai2.m4a   # khong tai gi, chi doi file co san sang WAV cho Rubi
    py tai_nhac.py --list               # cho phep tai ca danh sach phat (mac dinh chi tai 1 bai)
    py tai_nhac.py --the-nho E:\\rubi\\music   # chep thang vao thu muc nay (mac dinh tu tim the nho co thu muc rubi\\music)

Ket qua: WAV 22,05 kHz, mono, 16 bit (khoang 2,6 MB moi phut), ten khong dau, nam trong thu muc  nhac_rubi/  canh file nay.
Neu the nho cua Rubi dang cam vao laptop (co thu muc rubi\\music) thi file duoc chep thang vao do.

Luu y: YouTube chi cho tai nhac khi chu so huu cho phep. Dung cho nhac ban co quyen dung
(vi du YouTube Audio Library, nhac mien phi ban quyen, nhac cua chinh ban).
"""
import argparse, glob, os, re, shutil, subprocess, sys, tempfile, unicodedata

OUT_RATE = 22050
HERE = os.path.dirname(os.path.abspath(__file__))
OUT_DIR = os.path.join(HERE, "nhac_rubi")

try:
    sys.stdout.reconfigure(encoding="utf-8")
except Exception:
    pass


def ten_khong_dau(s, mac_dinh="bai hat"):
    s = s.replace("đ", "d").replace("Đ", "D")
    s = unicodedata.normalize("NFKD", s)
    s = "".join(c for c in s if not unicodedata.combining(c))
    s = re.sub(r"[^A-Za-z0-9 _()\-]", " ", s)       # bo ky tu la (FAT va man hinh Rubi chi can chu, so, dau cach)
    s = re.sub(r"\s+", " ", s).strip(" .-_")
    return (s[:60].strip() or mac_dinh)


def tim_ffmpeg():
    p = shutil.which("ffmpeg")
    if p:
        return p
    try:
        import imageio_ffmpeg
        return imageio_ffmpeg.get_ffmpeg_exe()
    except Exception:
        sys.exit("Chua co ffmpeg. Go:  py -m pip install -U imageio-ffmpeg")


def tim_the_nho():
    """Tim the nho cua Rubi dang cam vao may: o dia (hoac /Volumes, /media) co thu muc rubi/music."""
    cands = []
    if os.name == "nt":
        cands = [f"{c}:\\rubi\\music" for c in "DEFGHIJKLMNOPQRSTUVWXYZ"]
    else:
        cands = glob.glob("/Volumes/*/rubi/music") + glob.glob("/media/*/*/rubi/music") + glob.glob("/run/media/*/*/rubi/music")
    for p in cands:
        if os.path.isdir(p):
            return p
    return None


def ten_chua_dung(thu_muc, ten):
    p = os.path.join(thu_muc, ten + ".wav")
    n = 2
    while os.path.exists(p):
        p = os.path.join(thu_muc, f"{ten} ({n}).wav")
        n += 1
    return p


def doi_sang_wav(ffmpeg, nguon, dich):
    cmd = [ffmpeg, "-y", "-v", "error", "-i", nguon, "-vn", "-ac", "1", "-ar", str(OUT_RATE), "-sample_fmt", "s16", "-f", "wav", dich]
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode != 0 or not os.path.exists(dich) or os.path.getsize(dich) < 1000:
        raise RuntimeError("ffmpeg khong doi duoc: " + (r.stderr.strip()[-300:] or "khong ro loi"))


def tai_youtube(url, tmp, cho_playlist):
    try:
        import yt_dlp
    except ImportError:
        sys.exit("Chua co yt-dlp. Go:  py -m pip install -U yt-dlp")
    opts = {
        "format": "bestaudio/best",
        "outtmpl": os.path.join(tmp, "%(id)s.%(ext)s"),
        "noplaylist": not cho_playlist,
        "quiet": True,
        "no_warnings": True,
        "restrictfilenames": True,
    }
    out = []
    with yt_dlp.YoutubeDL(opts) as ydl:
        info = ydl.extract_info(url, download=True)
        entries = info.get("entries") if info and info.get("_type") == "playlist" else [info]
        for e in entries or []:
            if not e:
                continue
            fp = None
            rd = e.get("requested_downloads")
            if rd:
                fp = rd[0].get("filepath")
            if not fp:
                fp = ydl.prepare_filename(e)
            out.append((e.get("title") or "", fp))
    return out


def xu_ly_link(url, ffmpeg, dich_dirs, cho_playlist):
    ok = 0
    with tempfile.TemporaryDirectory() as tmp:
        try:
            files = tai_youtube(url, tmp, cho_playlist)
        except Exception as ex:
            print(f"  Khong tai duoc: {str(ex)[:200]}")
            return 0
        for title, fp in files:
            ok += luu_wav(ffmpeg, fp, ten_khong_dau(title), dich_dirs)
    return ok


def luu_wav(ffmpeg, nguon, ten, dich_dirs):
    with tempfile.TemporaryDirectory() as tmp:
        tam = os.path.join(tmp, "x.wav")
        try:
            doi_sang_wav(ffmpeg, nguon, tam)
        except Exception as ex:
            print(f"  Loi: {ex}")
            return 0
        mb = os.path.getsize(tam) / 1048576
        for d in dich_dirs:
            os.makedirs(d, exist_ok=True)
            dst = ten_chua_dung(d, ten)
            shutil.copyfile(tam, dst)
            print(f"  Xong: {os.path.basename(dst)}  ({mb:.1f} MB)  ->  {d}")
    return 1


def main():
    ap = argparse.ArgumentParser(description="Tai nhac YouTube -> WAV cho Rubi")
    ap.add_argument("links", nargs="*", help="link YouTube (de trong thi se hoi)")
    ap.add_argument("--file", action="store_true", help="cac muc la file co san (mp3, m4a, ...) can doi sang WAV, khong tai")
    ap.add_argument("--list", action="store_true", help="tai ca danh sach phat")
    ap.add_argument("--the-nho", metavar="THU_MUC", help="thu muc nhac tren the nho (mac dinh: tu tim)")
    a = ap.parse_args()

    ffmpeg = tim_ffmpeg()
    dich = [OUT_DIR]
    the = a.the_nho or tim_the_nho()
    if the:
        dich.append(the)
        print(f"Thay the nho cua Rubi: {the}  (file se duoc chep vao day luon)")
    else:
        print("Khong thay the nho cua Rubi. File nam trong thu muc: " + OUT_DIR)
        print("(cam the nho vao laptop roi chay lai, hoac chep file sang the vao thu muc rubi\\music)")

    if a.links and a.file:
        n = 0
        for f in a.links:
            print(f"Doi file: {f}")
            n += luu_wav(ffmpeg, f, ten_khong_dau(os.path.splitext(os.path.basename(f))[0]), dich)
        print(f"Xong {n}/{len(a.links)} file.")
        return

    def lam(links):
        n = 0
        for u in links:
            print(f"Dang tai: {u}")
            n += xu_ly_link(u, ffmpeg, dich, a.list)
        return n

    if a.links:
        lam(a.links)
        return
    print("Dan link YouTube roi bam Enter (de trong + Enter de thoat).")
    while True:
        try:
            s = input("\nLink: ").strip()
        except (EOFError, KeyboardInterrupt):
            break
        if not s:
            break
        links = [x for x in re.split(r"\s+", s) if x.startswith("http")]
        if not links:
            print("  Khong thay link nao (link phai bat dau bang http).")
            continue
        lam(links)
    print("Tam biet. Nho: day the nho vao Rubi, bat nhac tren man hinh Rubi.")


if __name__ == "__main__":
    main()
