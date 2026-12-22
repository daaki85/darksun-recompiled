#!/usr/bin/env python3
"""Checks a pointer trace alone (DS_POINTER_TRACE, runtime/pointer_test.h), with no pictures: for a run whose
shots cannot be read here (the Windows runner's, which leave it only encrypted; a player's self-test zip).

From the numbers the program wrote at each picture and each mouse event:
  - our arrow's tip against the system pointer, in window pixels, once the hand has been still two pictures
  - moves dropped (and how many while the map was busy)
  - events scaled with a logical size other than the picture shown just before
  - the game point changed with no mouse event (the pointer moved without the hand)

    python3 tests/pointer_trace_check.py trace.csv
"""
import csv
import sys


def main():
    rows = list(csv.DictReader(open(sys.argv[1])))
    # (from the second mouse event on: the first is the pointer found in the window as it opened, and the time
    # before the next is the run's own setup, which may move the game's pointer by its scripted clicks)
    ev = [i for i, r in enumerate(rows) if r['line'] == 'event']
    rows = rows[ev[1]:] if len(ev) > 1 else rows
    pics = events = drawn = far = dropped = busy = scaled = alone = 0
    outside = cursor_errors = 0
    worst = []
    last_view = None
    last_event_t = -1.0
    last_point = None
    still = 0
    last_hand = None
    for r in rows:
        if r['line'] == 'event':
            events += 1
            last_event_t = float(r['t'])
            if r['dropped']:
                dropped += 1
                busy += r['answer'] == 'busy'
            if last_view and last_view != '43' and r['logical_w'] not in ('', '1920'):
                scaled += 1
            if not r['dropped'] and r['game_x']:
                last_point = (r['game_x'], r['game_y'])
            continue
        pics += 1
        last_view = r['view']
        hand = (r['hand_win_x'], r['hand_win_y'])
        still = still + 1 if hand == last_hand else 0
        last_hand = hand
        if last_point and (r['game_x'], r['game_y']) != last_point and r['dropped'] != 'lock-missed':
            alone += 1
            last_point = (r['game_x'], r['game_y'])
        width = int(r['window_w'] or 1920)
        if r.get('picture_right') and last_view != '43':
            left, top, right, bottom = (int(r['picture_' + k]) for k in ('left', 'top', 'right', 'bottom'))
            width = right - left
            inside = left <= int(hand[0]) < right and top <= int(hand[1]) < bottom
            if not inside:
                outside += 1
                cursor_errors += r['system_cursor'] != '1' or r['ours_drawn'] == '1'
                continue
            cursor_errors += r['system_cursor'] == '1' or (r['own_pointer'] == '1' and r['ours_drawn'] != '1')
        if r['ours_drawn'] == '1' and still >= 2:
            drawn += 1
            dx = abs(int(r['ours_win_x']) - int(r['hand_win_x']))
            dy = abs(int(r['ours_win_y']) - int(r['hand_win_y']))
            scale = int(r['ours_scale'] or 1) * width / 1920
            if max(dx, dy) > max(1.5, scale):
                far += 1
                if len(worst) < 12:
                    worst.append(f"  t {r['t']}: {r['view']} window {r['window_w']}x{r['window_h']}{' full' if r['full'] == '1' else ''}"
                                 f" hand {hand[0]},{hand[1]} arrow tip {r['ours_win_x']},{r['ours_win_y']}")
    print(f'{pics} pictures, {events} mouse events')
    print(f'our arrow drawn with the hand still: {drawn} pictures, {far} with its tip off the hand by more than a drawn pixel')
    print('\n'.join(worst))
    print(f'outside the picture: {outside} frames, cursor visibility errors across all wide frames: {cursor_errors}')
    print(f'moves dropped: {dropped} ({busy} while the map was busy)')
    print(f'events scaled for another picture than the one shown: {scaled}')
    print(f'game point changed with no mouse event: {alone}')
    return 0 if pics else 1        # (a trace with no picture in it checked nothing)


if __name__ == '__main__':
    sys.exit(main())
