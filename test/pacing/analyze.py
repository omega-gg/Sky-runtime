# Reads the timing logs of the pacing test and prints a line per log.
#     python analyze.py <fps> <log.txt>...
# A frame shows on the first swap after the item takes it, and stays until the next frame shows.
#   hidden:  frames replaced before any swap (never on screen).
#   holds:   how many refreshes each shown frame stays, against the cadence of the fps.
#   breaks:  holds off the cadence (60 fps: not 1. 24 fps: not 2 or 3, or a 3:2 pair broken).
#   arrival: the spacing of the frames as the item takes them (sd, the earlier doc metric).
import bisect, statistics, sys
from collections import Counter

fps = float(sys.argv[1])

for path in sys.argv[2:]:
    swaps, frames, rate = [], [], 0
    for line in open(path):
        tag, time, value = line.split()
        if tag == 'S':
            swaps.append(int(time))
        else:
            frames.append(int(time))
            rate = int(value) or rate

    if len(frames) < 10:
        print(path, 'no frames')
        continue

    start, end = frames[0] + 3e9, frames[-1] - 1e9
    frames = [t for t in frames if start <= t <= end]
    swaps  = [t for t in swaps  if start <= t <= end + 1e9]
    seconds = (end - start) / 1e9

    period = 1e12 / rate
    gaps = [b - a for a, b in zip(swaps, swaps[1:])]

    # NOTE: The swap each frame shows on, the last frame before a swap wins.
    shown = {}
    for t in frames:
        i = bisect.bisect_right(swaps, t)
        if i < len(swaps):
            shown[i] = t
    hidden = len(frames) - len(shown)

    order = sorted(shown)
    holds = [round((swaps[b] - swaps[a]) / period) for a, b in zip(order, order[1:])]
    count = Counter(holds)

    if fps > 40:
        breaks = sum(1 for h in holds if h != 1)
    else:
        breaks = sum(1 for h in holds if h not in (2, 3))
        breaks += sum(1 for a, b in zip(holds, holds[1:]) if a == b and a in (2, 3))

    arrival = [(b - a) / 1e6 for a, b in zip(frames, frames[1:])]

    print('%-28s frames %5.2f/s swaps %5.2f/s (gap median %.2f ms) hidden %d '
          'breaks %d (%.2f%%) holds %s arrival sd %.2f ms max %.1f ms' % (
          path.split('/')[-1].split('\\')[-1], len(frames) / seconds, len(swaps) / seconds,
          statistics.median(gaps) / 1e6, hidden, breaks, 100 * breaks / max(len(holds), 1),
          dict(sorted(count.items())), statistics.pstdev(arrival), max(arrival)))
