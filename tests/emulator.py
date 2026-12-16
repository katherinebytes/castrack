"""End-to-end smoke test of the same G3A a player copies to the CG50."""
from pathlib import Path
import argparse
import hashlib
import re
import shutil
import struct
import subprocess
import tempfile
import zlib

ROOT = Path(__file__).resolve().parents[1]
EXE = ROOT / ".tools/emulator/build/emucasiocalc"
IMAGE = ROOT / "DistHW/CasTrack.g3a"
FILES = ("CTIME0.DAT", "CTIME1.DAT")


def checked(condition, message):
    if not condition:
        raise RuntimeError(message)


def parse_file(path):
    data = bytearray(path.read_bytes())
    checked(data[:8] == b'CTRKSAV\x01', f'bad save header in {path}')
    serial, size, checksum = struct.unpack_from('>III', data, 8)
    data[16:20] = bytes(4)
    checked(size == len(data) and zlib.crc32(data) == checksum, 'save size or checksum')
    checked(path.name == FILES[serial & 1], 'journal parity')
    settings = list(data[20:27])
    cursor, boards = 28, []
    for course in range(6 if data[27]&16 else 3):
        finishes, *splits = struct.unpack_from('>IIIII', data, cursor)
        cursor += 20
        scores = [struct.unpack_from('>IIHHBB', data, cursor + j * 14) for j in range(20)]
        cursor += 280
        n, step = struct.unpack_from('>HH', data, cursor)
        cursor += 4
        if finishes:
            count = min(finishes, 10)
            checked(scores[0][0] == splits[-1], 'best split mismatch')
            checked(list(splits) == sorted(splits) and splits[0] > 0, 'invalid split order')
            checked(scores[:count] == sorted(scores[:count], key=lambda row: row[:2]), 'order')
            checked(scores[10][1] == finishes, 'recent run missing')
            checked(n == (splits[-1] + step - 1) // step + 1, 'incomplete replay')
            end = struct.unpack_from('>H', data, cursor + 6 * (n - 1))[0]
            checked(0 <= end - (1640, 2220, 2816, 4320, 5016, 5856)[course]*(16 if course<3 else 8) <= 16, 'wrong ghost endpoint')
        else:
            checked(not n and not step and not any(splits), 'ghost on empty track')
        cursor += 6*n
        boards.append((finishes, scores, splits))
    if data[27] & 8:
        for i, (finishes, _, _) in enumerate(boards):
            checked(0 <= data[cursor+i] <= 12, 'invalid ghost livery')
            if not finishes:
                checked(not data[cursor+i], 'car for empty board')
        cursor += 6 if data[27]&16 else 4
    checked(cursor == len(data), 'unread trailer')
    return serial, settings, boards


def full_board(play, journal, run):
    """Make 11 real finishes, using just keypad events and the game's own saves."""
    # Each character describes 200 ms. The emulator holds a key for half
    # that interval. Dots leave the wheel alone for the full interval.
    keys = {'L': 'LEFT', 'R': 'RIGHT', 'V': 'VARS', '.': 'wait 200'}
    taps = (ROOT/'tests/coral-bay.taps').read_text().splitlines()
    lines = [','.join(keys[c] for c in trace) + ',wait 16500' for trace in taps]
    # Include two equal times, a checkpoint recovery and a late turn.
    routes = lines + ['wait 38000', 'wait 38000', 'wait 5400,F2,wait 43000',
                      lines[0], lines[2], 'wait 94,' + lines[0]]
    history = []
    for i, route in enumerate(routes, 1):
        # Enable auto gas on the first boot and hide the PB on the second.
        start = {1: 'F6,wait 2600', 2: 'F4,wait 2600'}.get(i, 'wait 2800')
        sequence = (f'EXE,{start},{route},shot result-{i}.png,'
                    f'F1,wait 450,shot board-{i}.png')
        paged = i in (5, 6, 10, 11)
        if paged:
            sequence += (f',DOWN,wait 400,shot page-2-{i}.png,F1,wait 300,'
                         f'shot recent-{i}.png,DOWN,wait 330,shot recent-page-2-{i}.png')
        if i == 11:
            sequence += ',F3,wait 400,shot goals.png,F2,wait 11300,shot replay.png'
        play(f'run-{i}', sequence, date=f'2026-12-{i+1:02} 13:00', delay=1900)
        _, _, boards = journal()[-1]
        checked([b[0] for b in boards] == [i, 0, 0,0,0,0], 'wrong track or finish count')
        scores = boards[0][1]
        history.append(scores[10])
        n = min(i, 10)
        checked(scores[:n] == sorted(history, key=lambda row: row[:2])[:10], 'best ten')
        checked(scores[10:10+n] == history[::-1][:10], 'recent ten')
        if paged:
            for title, second in [('board', 'page-2'), ('recent', 'recent-page-2')]:
                first_page = (run / f'{title}-{i}.png').read_bytes()
                next_page = (run / f'{second}-{i}.png').read_bytes()
                checked((first_page == next_page) == (i == 5), f'page flip on {title}')
        print(f'ok  run {i}, latest {scores[10][0]/128:.3f}s, best {scores[0][0]/128:.3f}s')
    checked(history[5][0] == history[6][0], 'expected time tie')
    checked(history[7][4] == 1, 'missing recovery')
    checked(history[0] not in scores[10:] and history[0] in scores[:10], 'wrong eviction')
    checked(scores[0][0] <= 27.5*128, 'gold target missed')
    print('All leaderboard checks passed.')


def medal_rivals(play, journal, run):
    """Watch each built-in driver, then beat bronze on a fresh board."""
    sequence = 'F1,shot empty.png,F2,wait 800,shot demo.png,EXIT,F3'
    for course in range(6):
        sequence += f',shot gold-{course}.png'
        for tier in ('gold', 'silver', 'bronze'):
            sequence += (f',F2,wait 970,shot {tier}-replay-{course}.png,EXIT,'
                         f'wait 220,shot {tier}-return-{course}.png,DOWN')
        sequence += ',RIGHT'
    play('watch', sequence)
    checked(not journal(), 'watching a medal run wrote to the leaderboard')
    for i in range(6):
        checked((run/f'gold-{i}.png').read_bytes() == (run/f'gold-return-{i}.png').read_bytes(),
                'watching a rival changed its selection')
    replays = {p.read_bytes() for p in run.glob('*-replay-*.png')}
    checked(len(replays) == 18, 'some rival replays are missing or identical')
    play('race', 'F1,F3,UP,shot bronze.png,EXE,F6,wait 9650,shot gap.png,'
                 'wait 32300,shot result.png,F1,wait 300,shot first.png,F3,'
                 'shot pb.png,F1,shot rival.png,EXIT,F2,wait 1430,shot personal.png')
    _, _, boards = journal()[-1]
    checked([b[0] for b in boards] == [1,0,0,0,0,0], 'rival runs counted as personal times')
    checked(31*128 < boards[0][1][0][0] < 38*128, 'player did not beat the bronze driver')
    checked((run/'pb.png').read_bytes() != (run/'rival.png').read_bytes(), 'split toggle')
    print('ok  18 rival replays, bronze challenge, personal board and split comparison')


def showcase(play, journal, run, paths):
    """Drive and replay a night run on the packaged SH4 add-in."""
    play('speed', 'F5,wait 300,shot test.png,EXE,wait 3200,shot pilot.png,'
                  'wait 12600,shot speed.png,EXIT,wait 450,shot home.png')
    checked(not journal(), 'speed test recorded a race')
    checked((run/'test.png').read_bytes() != (run/'speed.png').read_bytes(), 'missing speed result')
    play('stunt', 'ALPHA,RIGHT,RIGHT,wait 400,F2,F1,RIGHT,wait 500,shot gt.png,EXE,wait 550,'
                  'EXE,F6,wait 21630,ALPHA,ALPHA,wait 80,shot roll.png,'
                  'wait 1230,shot landing.png,VARS,wait 115,shot nitro.png,'
                  'wait 73000,shot finish.png,F1,wait 250,shot saved.png')
    serial, opts, boards = journal()[-1]
    checked(opts[0]==1 and opts[4] and opts[6]==2, 'garage, throttle or track')
    checked([b[0] for b in boards]==[0,0,1,0,0,0], 'wrong event saved')
    data = (paths / FILES[serial&1]).read_bytes()
    checked(data[27]&15==15 and data[-4]==8, 'night GT livery missing')
    # First two courses have no samples. Each course header is 304 bytes.
    trace = data[28+304*3:-6-304*3]
    checked(any(b&240 for b in trace[5::6]), 'no recorded roll')
    checked(any(b>>6==3 for b in trace[4::6]), 'no recorded nitro')
    play('cameras', 'F1,F2,wait 800,EXE,shot paused.png,F4,shot clean.png,ALPHA,'
                    'shot day.png,F3,shot chase.png,F3,shot low.png,F3,shot wide.png,'
                    'F3,shot cockpit.png,F4,F6,EXE,wait 1300,shot slow.png,EXIT,'
                    'wait 250,shot times.png')
    shots = ('paused','clean','day','chase','low','wide','cockpit','slow')
    checked(len({(run/f'{k}.png').read_bytes() for k in shots})==len(shots), 'camera did not change')
    checked((run/'times.png').read_bytes()==(run/'saved.png').read_bytes(), 'replay changed times')
    checked(journal()[-1][0]==serial, 'replay changed storage')
    print('ok  speed test, night GT, barrel roll, landing, nitro, reboot, replay cameras and lighting')


def ultra(play, journal, run):
    """Compare identical held grids, then run both fixed workloads after reboot."""
    play('graphics',
         'ALPHA,F3,DOWN,RIGHT,EXIT,wait 500,EXE,wait 3700,shot full-grid.png,'
         'EXIT,F2,wait 400,F3,DOWN,RIGHT,shot setup-ultra.png,EXIT,wait 500,EXE,wait 3700,'
         'shot ultra-grid.png,EXIT,F2,wait 500,shot home-ultra.png')
    serial, settings, boards = journal()[-1]
    checked(settings[2]==4 and not any(b[0] for b in boards), 'Ultra setting or unfinished run')

    def image(name):
        return (run/(name+'.png')).read_bytes()

    checked(image('full-grid') != image('ultra-grid'), 'Full and Ultra look identical')
    play('ultra-reload',
         'EXE,wait 3700,shot reloaded.png,EXIT,F2,wait 300,F5,wait 300,shot ultra-empty.png,'
         'EXE,wait 5250,shot ultra-drive.png,wait 10600,shot ultra-speed.png,'
         'F1,wait 300,shot full-empty.png,EXE,wait 15900,shot full-speed.png,'
         'F1,wait 350,shot ultra-again.png,F3,UP,UP,EXE,wait 350,shot locked.png,'
         'EXIT,EXIT,wait 300,shot home-again.png')
    checked(image('reloaded') == image('ultra-grid'), 'Ultra grid changed after reload')
    checked(image('ultra-speed') == image('ultra-again'), 'lost Ultra test result')
    checked(len({image(k) for k in ('ultra-empty','ultra-speed','full-empty','full-speed')})==4,
            'missing or mixed benchmark results')
    checked(image('home-ultra') == image('home-again'), 'clock or setup changed')
    checked(journal()[-1][0]==serial, 'speed test changed the journal')
    print('ok  Ultra on held grid, settings on reboot, independent Full and Ultra results, stock lock')


def upgrade_summer(play, run, source):
    # Recreate the previous format from real Summer finishes. The three
    # unused Rush boards are empty and the old livery trailer had one pad.
    folder = run/'upgrade'
    disk = folder/'storage/fls0'
    disk.mkdir(parents=True)
    serial, settings, boards = parse_file(source)
    checked(len(boards)==6 and not any(b[0] for b in boards[3:]), 'expected only Summer times')
    data = bytearray(source.read_bytes())
    start = len(data) - 6 - 3*304
    data[start:] = data[-6:-3] + b'\0'
    data[27] &= ~16
    struct.pack_into('>II', data, 12, len(data), 0)
    struct.pack_into('>I', data, 16, zlib.crc32(data))
    (disk/source.name).write_bytes(data)
    play('upgrade','F2,RIGHT,EXE,wait 700,shot upgraded.png',folder=folder)
    play('reopen','shot reopened.png',folder=folder)
    save = disk/FILES[(serial+1)&1]
    new_serial, options, after = parse_file(save)
    checked(new_serial==serial+1 and options[1:]==settings[1:] and after==boards, 'upgrade lost scores')
    checked(save.read_bytes()[28:start]==data[28:start], 'upgrade changed Summer replays')
    checked((folder/'upgraded.png').read_bytes()==(folder/'reopened.png').read_bytes(), 'upgrade reload')
    print('ok  three-course save upgraded, Summer ghosts intact, Rush boards empty')


def rush(play, journal, run, course):
    # Start from empty storage. Finish on throttle alone, then relaunch
    # and play back the newly recorded long-distance ghost.
    name=('jade','forge','orbital')[course-3]
    night='ALPHA,' if course!=3 else ''
    drive_ms=(108000,122000,153000)[course-3]
    route=('RIGHT,'*course + night + 'wait 420,shot select.png,F3,DOWN,RIGHT,RIGHT,EXIT,'
           'wait 520,EXE,F6,wait 5850,shot race.png,wait 8500,shot approach.png,'
           f'wait {drive_ms-11000},shot finish.png,F1,wait 320,shot record.png')
    play(name,route)
    serial,options,boards=journal()[-1]
    checked(options[6]==course and options[2]==4, 'wrong course or graphics')
    checked([b[0] for b in boards]==[int(i==course) for i in range(6)], 'wrong finish')
    play('reload','F1,wait 390,shot saved.png,F2,wait 12200,shot playback.png,EXIT')
    checked((run/'record.png').read_bytes()==(run/'saved.png').read_bytes(),'lost Rush board')
    checked(journal()[-1][0]==serial,'replay wrote to save')
    print(f'ok  {name} full Ultra run, checkpoint times, ghost endpoint, reload and playback')


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--emulator", default=str(EXE if EXE.exists() else "emucasiocalc"))
    mode=parser.add_mutually_exclusive_group()
    mode.add_argument("--history", action="store_true", help="test 11 races and both pages")
    mode.add_argument("--showcase", action="store_true", help="test stunts, garage and replay cameras")
    mode.add_argument("--rivals", action="store_true", help="watch all medal runs and race bronze")
    mode.add_argument("--ultra", action="store_true", help="check Ultra, reboot and both benchmark modes")
    mode.add_argument("--rush", type=int, choices=(1,2,3), help="finish and reload a Rush course")
    args = parser.parse_args()
    binary = shutil.which(args.emulator)
    checked(binary, "Install emuCasioCalc or pass --emulator PATH")
    command = str(Path(binary).resolve())
    (ROOT / "build").mkdir(exist_ok=True)
    run = Path(tempfile.mkdtemp(dir=ROOT / "build", prefix="device-check-"))
    print(f"Testing in {run}", flush=True)
    # A rebuilding checkout must not hot-reload the game midway through the test.
    image = run / IMAGE.name
    shutil.copyfile(IMAGE, image)
    paths = run / "storage/fls0"
    paths.mkdir(parents=True)
    fingerprint = hashlib.sha256(image.read_bytes()).hexdigest()
    print(f"G3A SHA-256 {fingerprint}", flush=True)

    def journal():
        return sorted(parse_file(paths/name) for name in FILES if (paths/name).exists())

    def play(name, commands, date="2026-12-12 13:00", folder=run, delay=900):
        print(f"Booting {name}", flush=True)
        sequence = f"wait {delay}," + commands
        proc = subprocess.run([command, "--headless", "--model", "cg50", "--timing", "realistic",
                               "--clock", date, "--keys", sequence, str(image)],
                              cwd=folder, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                              text=True, timeout=420)
        (folder / (name + '.log')).write_text(proc.stdout)
        checked(proc.returncode == 0 and 'changed: reloading' not in proc.stdout, proc.stdout)
        for filename in re.findall(r'shot ([\w-]+\.png)', sequence):
            shot = folder / filename
            checked(shot.exists() and shot.stat().st_size > 3000, f"missing frame {filename}")
            checked(struct.unpack_from('>II', shot.read_bytes(), 16) == (792,448), "LCD dimensions")
        checked(hashlib.sha256(IMAGE.read_bytes()).hexdigest()==fingerprint, 'G3A changed during tests')

    if args.rush:
        rush(play, journal, run, args.rush+2)
        return
    if args.history:
        full_board(play, journal, run)
        return
    if args.showcase:
        showcase(play, journal, run, paths)
        return
    if args.rivals:
        medal_rivals(play, journal, run)
        return
    if args.ultra:
        ultra(play, journal, run)
        return

    play('manual',
         'EXE,wait 3550,shot ready.png,wait 1000,shot waiting.png,'
         'OPTN,wait 300,shot underway.png,UP,UP,UP,LEFT,wait 400,shot steering.png,'
         'SHIFT,EXIT,wait 400,shot paused-manual.png,F2,wait 450,shot returned.png')
    checked((run/'ready.png').read_bytes()==(run/'waiting.png').read_bytes(),
            'timer running before launch')
    checked((run/'underway.png').read_bytes()!=(run/'ready.png').read_bytes(), 'OPTN throttle')
    checked(not journal(), 'unfinished race saved')
    print("ok  manual start, clock held on grid, OPTN throttle, no unfinished score", flush=True)

    play('summer1',
         'shot home.png,F4,wait 300,shot controls.png,EXIT,F3,wait 300,shot setup.png,'
         'EXE,DOWN,DOWN,EXE,wait 300,shot locked.png,EXIT,EXIT,wait 300,'
         'EXE,wait 1000,F6,wait 500,shot start.png,wait 4400,shot coral-bay.png,'
         'wait 4600,shot coast.png,wait 6300,shot bridge.png,'
         'wait 10600,shot approach.png,wait 11650,shot finish-camera.png,'
         'wait 1600,shot first.png,F1,wait 300,shot first-board.png,F3,wait 300,shot goals.png,'
         'EXIT,F2,wait 5000,shot replay.png,EXE,RIGHT,wait 450,shot paused-replay.png,EXIT,'
         'wait 400,EXIT,wait 450,shot best.png')
    serial, settings, boards = journal()[-1]
    checked(boards[0][0] == 1 and boards[0][1][0][0] == 4617, 'Summer 1 RTC mismatch')
    checked([b[0] for b in boards] == [1,0,0,0,0,0] and settings[4]==1, 'track isolation and auto gas')
    checked((run/'first-board.png').read_bytes() != (run/'goals.png').read_bytes(), 'goals navigation')
    print("ok  first finish, 3 checkpoints, best ghost, replay, locked clock, goals", flush=True)

    play('repeat',
         'shot reload.png,EXE,wait 4800,F2,wait 4400,shot ghost.png,'
         'EXIT,wait 300,shot pause.png,EXE,wait 42000,shot second.png,'
         'F1,wait 350,shot leaderboard.png,F1,wait 350,shot recent.png,'
         'EXIT,wait 350,F2,wait 480,shot garage.png,RIGHT,EXE,wait 400,shot new-paint.png')
    checked((run/'reload.png').read_bytes() == (run/'best.png').read_bytes(), 'state on relaunch')
    repeated, settings, boards = journal()[-1]
    checked(repeated > serial and len(journal()) == 2 and settings[0]==1, 'alternating save files')
    checked(boards[0][0] == 2 and boards[0][1][10][4] == 1, 'recovery history')
    checked(boards[0][1][0][0] < boards[0][1][1][0], 'recovery lost time')
    checked(boards[0][1][10][0] == boards[0][1][1][0], 'recent run mismatch')
    print("ok  relaunch, checkpoint return, previous best, sorted history, paint", flush=True)

    play('summer2',
         'RIGHT,wait 550,shot summer-2.png,EXE,wait 5200,shot ember-mesa.png,'
         'wait 11600,shot ramp.png,wait 11500,shot desert.png,wait 32500,shot result-2.png')
    _, settings, boards = journal()[-1]
    checked(settings[6]==1 and [b[0] for b in boards]==[2,1,0,0,0,0], 'Summer 2 selection')
    checked(boards[1][1][0][0]==7090, 'Summer 2 RTC mismatch')
    print("ok  Summer 2 in a new process, original records intact", flush=True)

    play('summer3',
         'RIGHT,wait 500,shot summer-3.png,EXE,wait 5600,shot cloud-pass.png,'
         'wait 16100,shot launch.png,wait 750,shot airborne.png,wait 19100,shot mountain.png,'
         'wait 16400,shot alpine.png,wait 21600,shot result-3.png,F1,wait 350,shot board-3.png,'
         'LEFT,wait 350,shot board-2.png,LEFT,wait 350,shot board-1.png',
         date="2026-12-12 23:59")
    latest, settings, boards = journal()[-1]
    checked([b[0] for b in boards]==[2,1,1,0,0,0] and settings[6]==2, 'Summer 3 selection')
    checked(boards[2][1][0][0]==9476, 'Summer 3 RTC mismatch')
    checked(boards[2][1][0][2] == (26<<9 | 12<<5 | 13), 'midnight date')
    checked((run/'leaderboard.png').read_bytes()==(run/'board-1.png').read_bytes(), 'wrong table after switching')
    print("ok  Summer 3 across midnight, switched among all three boards", flush=True)
    upgrade_summer(play, run, paths/FILES[latest&1])

    # Simulate a damaged last write, isolated from all player storage.
    broken = paths/FILES[latest&1]
    data = bytearray(broken.read_bytes())
    data[-1] ^= 1
    broken.write_bytes(data)
    play('restore', 'shot recovered.png,F3,DOWN,LEFT,EXIT,wait 400,shot repaired.png')
    recovered, settings, boards = journal()[-1]
    checked(recovered==latest and [b[0] for b in boards]==[2,1,0,0,0,0] and settings[2]==1, 'journal recovery')

    folder = run/'foreign'
    disk = folder/'storage/fls0'
    disk.mkdir(parents=True)
    conflict = disk/FILES[1]
    conflict.write_bytes(b'pre-existing unrelated file')
    play('conflict','F2,RIGHT,EXE,wait 400,shot error.png,EXIT,wait 400,shot unsaved.png',folder=folder)
    checked(conflict.read_bytes()==b'pre-existing unrelated file', 'foreign file overwritten')
    print("ok  automatic recovery from backup and preservation of unrelated files")
    print("All calculator emulator checks passed.")


if __name__ == '__main__':
    main()
