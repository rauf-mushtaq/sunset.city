"""The moves make_moves.py makes (see there): every place in cm and every way in the body's own frame (x forward, y right, z up, from the
floor between the feet), every turn in degrees (to the right, up, leaning right).

Standing, the hips' middle is 93 cm up, the chest's turning point 123, the shoulders 145 (17 to each side), the eyes about 163.
"""


def book(m):
    move, k, Pose = m.move, m.k, m.Pose
    held, both, left_on, left_at, on_gun, hold_of = m.held, m.both, m.left_on, m.left_at, m.on_gun, m.hold_of
    at_chest, at_chest_way = m.at_chest, m.at_chest_way

    def merge(*parts, **more):
        d = {}
        for p in parts:
            d.update(p)
        d.update(more)
        return d

    standing = dict(hips=(0.0, 0.0, 0.0), hips_at=(0.0, 0.0, -2.0), chest=(0.0, 0.0, 0.0), head=(0.0, 0.0, 0.0),
                    l_foot=(0.0, -11.0, 9.0), l_toes=(-8.0, 0.0), l_knee=(0.0, 0.0),
                    r_foot=(0.0, 11.0, 9.0), r_toes=(8.0, 0.0), r_knee=(0.0, 0.0))
    arms_down = dict(r_hand=(6.0, 22.0, 94.0), r_dir=(0.15, 0.2, -1.0), r_side=(1.0, 0.0, 0.0), r_elbow=(-1.0, 0.3, 0.0),
                     l_hand=(6.0, -22.0, 94.0), l_dir=(0.15, -0.2, -1.0), l_side=(1.0, 0.0, 0.0), l_elbow=(-1.0, -0.3, 0.0))

    # ================================================================================================================ fists
    # A fighting stance: left foot forward, the body turned to the right, knees bent, hands up by the chin, chin down.
    stance = dict(hips=(35.0, 0.0, 0.0), hips_at=(0.0, 0.0, -6.0), chest=(5.0, -5.0, 0.0), head=(-38.0, -4.0, 0.0),
                  l_foot=(18.0, -12.0, 9.0), l_toes=(15.0, 0.0), l_knee=(0.0, 0.0),
                  r_foot=(-20.0, 16.0, 9.0), r_toes=(55.0, 0.0), r_knee=(0.0, 0.0))
    fists_up = dict(l_hand=(28.0, -8.0, 139.0), l_dir=(0.25, 0.1, 1.0), l_side=(-1.0, 0.0, 0.0), l_elbow=(0.0, -0.3, -1.0),
                    r_hand=(16.0, 9.0, 141.0), r_dir=(0.25, -0.1, 1.0), r_side=(-1.0, 0.0, 0.0), r_elbow=(0.0, 0.3, -1.0))
    guard = merge(stance, fists_up)

    def chin(pose, left=True, right=False):
        """the left hand (and the right) up by the chin, wherever the chest is turned in pose (the guard's keys before it filled in)"""
        full = merge(guard, *pose) if isinstance(pose, tuple) else merge(guard, pose)
        d = {}
        if left:
            d.update(l_hand=at_chest(full, (26.0, -8.0, 16.0)), l_dir=at_chest_way(full, (0.25, 0.1, 1.0)),
                     l_side=at_chest_way(full, (-1.0, 0.0, 0.0)), l_elbow=at_chest_way(full, (0.0, -0.3, -1.0)))
        if right:
            d.update(r_hand=at_chest(full, (16.0, 9.0, 18.0)), r_dir=at_chest_way(full, (0.25, -0.1, 1.0)),
                     r_side=at_chest_way(full, (-1.0, 0.0, 0.0)), r_elbow=at_chest_way(full, (0.0, 0.3, -1.0)))
        return d

    jab_out = dict(l_hand=(60.0, -2.0, 145.0), l_dir=(1.0, 0.0, 0.05), l_side=(0.0, 1.0, 0.0), l_elbow=(0.0, -1.0, -0.4),
                   chest=(14.0, -5.0, 0.0), head=(-48.0, -4.0, 0.0), hips=(38.0, 0.0, 0.0))
    move('Punch_Jab', 'a left jab, straight out from the guard and back', keys=[
        k(0.0, **guard),
        k(0.09, 'snap', **jab_out),
        k(0.14, 'linear', **jab_out),
        k(0.36, 'smooth', **guard),
    ])

    cross_out = dict(hips=(5.0, 0.0, 0.0), chest=(-15.0, -5.0, 0.0), head=(10.0, -4.0, 0.0),
                     r_hand=(57.0, 3.0, 145.0), r_dir=(1.0, 0.0, 0.05), r_side=(0.0, -1.0, 0.0), r_elbow=(0.0, 1.0, -0.4),
                     l_hand=(16.0, -6.0, 143.0), l_dir=(0.2, 0.15, 1.0),
                     r_foot=(-18.0, 15.0, 14.0), r_toes=(20.0, -25.0))
    move('Punch_Cross', 'a right cross: the back foot turns, the hips and the shoulders drive the right hand straight out', keys=[
        k(0.0, **guard),
        k(0.12, 'snap', **cross_out),
        k(0.17, 'linear', **cross_out),
        k(0.42, 'smooth', **guard),
    ])

    hook_out = dict(hips=(62.0, 0.0, 0.0), chest=(13.0, -5.0, 0.0), head=(-73.0, -4.0, 0.0),
                    l_hand=(44.0, 8.0, 145.0), l_dir=(0.3, 1.0, 0.0), l_side=(0.0, 0.0, 1.0), l_elbow=(0.0, -1.0, 0.3),
                    l_foot=(18.0, -12.0, 11.0), l_toes=(45.0, -10.0))
    move('Punch_HookLeft', 'a left hook: the elbow up, the fist swung round with the hips', keys=[
        k(0.0, **guard),
        k(0.10, 'in', hips=(25.0, 0.0, 0.0), chest=(0.0, -5.0, 0.0), head=(-25.0, -4.0, 0.0),
          l_hand=(30.0, -28.0, 142.0), l_dir=(0.6, 0.3, 0.75), l_side=(0.0, 0.3, 1.0), l_elbow=(0.0, -1.0, 0.0)),
        k(0.20, 'snap', **hook_out),
        k(0.25, 'linear', **hook_out),
        k(0.46, 'smooth', **guard),
    ])

    upper_out = dict(hips_at=(0.0, -2.0, -3.0), hips=(0.0, 0.0, -4.0), chest=(-15.0, 8.0, -5.0), head=(15.0, 4.0, 0.0),
                     r_hand=(38.0, 4.0, 157.0), r_dir=(0.25, -0.05, 1.0), r_side=(-0.2, -1.0, 0.0), r_elbow=(0.4, 0.2, -1.0),
                     r_foot=(-18.0, 15.0, 13.0), r_toes=(20.0, -20.0))
    move('Punch_Uppercut', 'a right uppercut: down on the right side, then up through the fist', keys=[
        k(0.0, **guard),
        k(0.14, 'in', hips_at=(0.0, 2.0, -14.0), hips=(30.0, 0.0, 8.0), chest=(0.0, -10.0, 10.0), head=(-30.0, 4.0, -8.0),
          r_hand=(24.0, 14.0, 110.0), r_dir=(0.5, -0.1, 0.85), r_side=(0.0, -1.0, 0.2), r_elbow=(0.0, 0.3, -1.0)),
        k(0.26, 'snap', **upper_out),
        k(0.32, 'linear', **upper_out),
        k(0.52, 'smooth', **guard),
    ])

    body_out = dict(hips=(65.0, 0.0, 0.0), chest=(10.0, -15.0, -8.0), head=(-72.0, 6.0, 8.0),
                    l_hand=(42.0, 6.0, 110.0), l_dir=(0.3, 1.0, 0.1), l_side=(0.0, 0.0, 1.0), l_elbow=(0.0, -1.0, 0.0))
    move('Punch_Body', 'a left hook to the body: down low, the fist round into the ribs', keys=[
        k(0.0, **guard),
        k(0.12, 'in', hips_at=(0.0, -3.0, -16.0), hips=(30.0, 0.0, -6.0), chest=(0.0, -15.0, -8.0), head=(-30.0, 6.0, 8.0),
          l_hand=(30.0, -26.0, 114.0), l_dir=(0.6, 0.3, 0.6), l_side=(0.0, 0.3, 1.0), l_elbow=(0.0, -1.0, -0.2)),
        k(0.24, 'snap', hips_at=(0.0, -3.0, -16.0), **body_out),
        k(0.30, 'linear', hips_at=(0.0, -3.0, -16.0), **body_out),
        k(0.52, 'smooth', **guard),
    ])

    move('Punch_OneTwo', 'a jab, then a right cross straight after it', keys=[
        k(0.0, **guard),
        k(0.09, 'snap', **jab_out),
        k(0.13, 'linear', **jab_out),
        k(0.24, 'smooth', **guard),
        k(0.34, 'snap', **cross_out),
        k(0.39, 'linear', **cross_out),
        k(0.64, 'smooth', **guard),
    ])

    # ================================================================================================================ kicks
    chamber = dict(hips=(-20.0, 0.0, -10.0), hips_at=(0.0, -4.0, -4.0), chest=(20.0, -5.0, 5.0), head=(0.0, -4.0, 5.0),
                   r_foot=(13.0, 18.0, 56.0), r_toes=(0.0, -60.0), r_knee=(0.0, 20.0), l_toes=(-40.0, 0.0),
                   r_hand=(-5.0, 30.0, 112.0), r_dir=(-0.3, 0.3, -1.0), r_side=(1.0, 0.0, 0.0), r_elbow=(-0.5, 1.0, 0.0))
    chamber.update(chin(chamber))
    round_out = dict(hips=(-75.0, 0.0, -30.0), hips_at=(0.0, -10.0, -2.0), chest=(20.0, 0.0, 10.0), head=(55.0, 0.0, 20.0),
                     r_foot=(78.0, -12.0, 110.0), r_toes=(-20.0, -5.0), r_knee=(-70.0, 30.0), l_toes=(-110.0, 0.0),
                     r_hand=(-22.0, 24.0, 106.0))
    round_out.update(chin((chamber, round_out)))
    move('Kick_Roundhouse', 'a right roundhouse: the knee up, the hips turned over, the shin across at the ribs', keys=[
        k(0.0, **guard),
        k(0.14, 'smooth', **chamber),
        k(0.26, 'snap', **round_out),
        k(0.33, 'linear', **round_out),
        k(0.48, 'smooth', **chamber),
        k(0.72, 'smooth', **guard),
    ])

    side_chamber = dict(hips=(-80.0, 0.0, -8.0), hips_at=(0.0, 0.0, -6.0), chest=(10.0, 0.0, 0.0), head=(70.0, -4.0, 8.0),
                        r_foot=(10.0, 6.0, 72.0), r_toes=(-90.0, -10.0), r_knee=(-90.0, 40.0), l_toes=(-90.0, 0.0),
                        r_hand=(4.0, 22.0, 128.0), r_dir=(0.3, -0.3, 1.0))
    side_chamber.update(chin(side_chamber))
    side_out = dict(hips=(-90.0, 0.0, -35.0), hips_at=(-6.0, -4.0, -4.0), chest=(0.0, 0.0, -10.0), head=(90.0, -4.0, 40.0),
                    r_foot=(84.0, 2.0, 95.0), r_toes=(-90.0, 10.0), r_knee=(-90.0, 0.0), l_toes=(-100.0, 0.0),
                    r_hand=(-8.0, 26.0, 120.0))
    side_out.update(chin((side_chamber, side_out)))
    move('Kick_Side', 'a right side kick: turned side on, the heel driven straight out, leaning away', keys=[
        k(0.0, **guard),
        k(0.15, 'smooth', **side_chamber),
        k(0.28, 'snap', **side_out),
        k(0.38, 'linear', **side_out),
        k(0.52, 'smooth', **side_chamber),
        k(0.76, 'smooth', **guard),
    ])

    low_out = dict(hips=(-55.0, 0.0, -12.0), hips_at=(0.0, -6.0, -8.0), chest=(25.0, -5.0, 5.0), head=(30.0, -10.0, 6.0),
                   r_foot=(55.0, -4.0, 46.0), r_toes=(-30.0, -10.0), r_knee=(-60.0, 20.0), l_toes=(-80.0, 0.0),
                   r_hand=(-15.0, 28.0, 108.0))
    low_out.update(chin(low_out))
    move('Kick_Low', 'a right low kick: the shin swung into the thigh', keys=[
        k(0.0, **guard),
        k(0.12, 'smooth', hips=(10.0, 0.0, -4.0), r_foot=(-8.0, 20.0, 30.0), r_toes=(30.0, -40.0), r_knee=(0.0, 20.0), l_toes=(-20.0, 0.0)),
        k(0.24, 'snap', **low_out),
        k(0.30, 'linear', **low_out),
        k(0.56, 'smooth', **guard),
    ])

    push_chamber = dict(hips=(20.0, 8.0, 0.0), chest=(5.0, 0.0, 0.0), head=(-25.0, -8.0, 0.0),
                        l_foot=(28.0, -10.0, 66.0), l_toes=(10.0, 30.0), l_knee=(0.0, 40.0))
    push_out = dict(hips=(15.0, 15.0, 0.0), hips_at=(-8.0, 0.0, -2.0), chest=(5.0, -5.0, 0.0), head=(-20.0, -15.0, 0.0),
                    l_foot=(70.0, -6.0, 96.0), l_toes=(5.0, 70.0), l_knee=(0.0, 30.0))
    move('Kick_Push', 'a push kick off the front foot: the knee up, the sole of the foot driven into the stomach', keys=[
        k(0.0, **guard),
        k(0.15, 'smooth', **push_chamber),
        k(0.27, 'snap', **push_out),
        k(0.34, 'linear', **push_out),
        k(0.46, 'smooth', **push_chamber),
        k(0.66, 'smooth', **guard),
    ])

    # ================================================================================================================ the knife
    # The knife is held like a gun's grip (its blade where a barrel would be): a fighting stance with it low in the right hand.
    hold_of('Knife')
    kstance = dict(stance, chest=(-5.0, -8.0, 0.0), head=(-28.0, -2.0, 0.0))
    knife_guard = merge(kstance, held((30.0, 14.0, 121.0), (1.0, -0.1, 0.35), (0.0, 0.0, 1.0)),
                        r_elbow=(-0.4, 0.6, -1.0), l_hand=(32.0, -9.0, 136.0), l_dir=(0.3, 0.1, 1.0), l_side=(-1.0, 0.0, 0.0),
                        l_elbow=(0.0, -0.4, -1.0))
    thrust = merge(held((62.0, 4.0, 121.0), (1.0, -0.05, 0.05), (0.0, 0.0, 1.0)),
                   hips=(5.0, 0.0, 0.0), chest=(-15.0, -8.0, 0.0), head=(10.0, -2.0, 0.0), r_elbow=(0.0, 1.0, -0.5),
                   l_hand=(14.0, -10.0, 128.0), r_foot=(-18.0, 15.0, 14.0), r_toes=(20.0, -25.0))
    move('Stab_Thrust', 'the knife driven straight in, off the back foot', keys=[
        k(0.0, **knife_guard),
        k(0.08, 'smooth', **held((16.0, 17.0, 112.0), (1.0, 0.0, 0.2), (0.0, 0.0, 1.0))),
        k(0.18, 'snap', **thrust),
        k(0.24, 'linear', **thrust),
        k(0.46, 'smooth', **knife_guard),
    ])

    slash = merge(held((44.0, -30.0, 126.0), (0.55, -0.8, -0.1), (0.0, 0.3, 1.0)),
                  hips=(-10.0, 0.0, 0.0), chest=(-20.0, -8.0, -4.0), head=(30.0, -2.0, 4.0), r_elbow=(0.0, 1.0, -0.3),
                  r_foot=(-18.0, 15.0, 14.0), r_toes=(10.0, -25.0))
    move('Stab_Slash', 'a slash across, right to left, the body turning with it', keys=[
        k(0.0, **knife_guard),
        k(0.12, 'in', **held((22.0, 40.0, 140.0), (0.3, 0.6, 0.75), (0.0, 0.0, 1.0)), hips=(45.0, 0.0, 0.0), chest=(15.0, -5.0, 0.0),
          head=(-60.0, -2.0, 0.0), r_elbow=(-0.6, 1.0, 0.2)),
        k(0.26, 'snap', **slash),
        k(0.32, 'linear', **slash),
        k(0.52, 'smooth', **knife_guard),
    ])

    back = merge(held((36.0, 30.0, 124.0), (0.6, 0.8, -0.1), (0.0, -0.3, 1.0)),
                 hips=(50.0, 0.0, 0.0), chest=(20.0, -5.0, 4.0), head=(-70.0, -2.0, -4.0), r_elbow=(0.0, 1.0, 0.0))
    move('Stab_Backhand', 'a backhand slash, left to right', keys=[
        k(0.0, **knife_guard),
        k(0.12, 'in', **held((16.0, -18.0, 134.0), (-0.2, -0.8, 0.5), (0.0, 0.0, 1.0)), hips=(10.0, 0.0, 0.0), chest=(-15.0, -5.0, 0.0),
          head=(5.0, -2.0, 0.0), r_elbow=(0.3, 1.0, -0.5)),
        k(0.26, 'snap', **back),
        k(0.32, 'linear', **back),
        k(0.52, 'smooth', **knife_guard),
    ])

    down = merge(held((52.0, 6.0, 116.0), (0.6, -0.05, -0.8), (0.8, 0.0, 0.6)),
                 hips=(15.0, -10.0, 0.0), hips_at=(4.0, 0.0, -14.0), chest=(-10.0, -18.0, 0.0), head=(-5.0, 10.0, 0.0),
                 r_elbow=(0.0, 0.6, -1.0), l_hand=(18.0, -12.0, 120.0))
    move('Stab_Overhead', 'the knife raised high and brought straight down', keys=[
        k(0.0, **knife_guard),
        k(0.18, 'smooth', **held((10.0, 18.0, 182.0), (-0.3, 0.0, 0.95), (-0.95, 0.0, -0.3)), chest=(0.0, 8.0, 0.0),
          head=(-35.0, -4.0, 0.0), r_elbow=(0.3, 1.0, 0.5)),
        k(0.34, 'snap', **down),
        k(0.40, 'linear', **down),
        k(0.62, 'smooth', **knife_guard),
    ])

    # ================================================================================================================ guns held
    # Each gun held two ways: aimed (the first frame, level and straight ahead: the game turns it where the camera looks) and low and
    # ready (the second). The left hand on the gun where SUPPORT (make_moves.py) says: the game keeps it there wherever the gun goes.
    def gun_pose(gun, palm, barrel=(1.0, 0.0, 0.0), top=(0.0, 0.0, 1.0), two=True, slide=0.0, **more):
        d = held(palm, barrel, top, gun)
        if two:
            d.update(left_on(gun, palm, barrel, top, slide))
        d.update(more)
        return d

    pistol_aim = gun_pose('Pistol', (46.0, 6.0, 149.0), chest=(0.0, -3.0, 0.0), head=(2.0, -6.0, 3.0),
                          r_elbow=(-0.2, 0.6, -1.0), l_elbow=(-0.2, -0.6, -1.0))
    pistol_ready = gun_pose('Pistol', (14.0, 22.0, 99.0), (0.75, -0.05, -0.65), (0.65, 0.0, 0.75), two=False,
                            r_elbow=(-1.0, 0.4, 0.0))
    pistol_low = gun_pose('Pistol', (36.0, 7.0, 128.0), (1.0, 0.0, -0.3), (0.3, 0.0, 1.0),
                          r_elbow=(-0.3, 0.6, -1.0), l_elbow=(-0.3, -0.6, -1.0))
    move('Hold_Pistol', 'the pistol held: aimed in both hands, and low and ready in the right', mode='hold', aim=1.0, ready='right',
         lefthand='Pistol', hold_frames=[Pose(**merge(standing, arms_down, pistol_aim)), Pose(**merge(standing, arms_down, pistol_ready))])

    smg_aim = gun_pose('SMG', (28.0, 13.0, 141.0), chest=(12.0, -4.0, 0.0), head=(-10.0, -8.0, 8.0),
                       r_elbow=(-0.1, 0.8, -0.7), l_elbow=(0.0, -0.3, -1.0))
    smg_ready = gun_pose('SMG', (20.0, 13.0, 120.0), (0.8, -0.45, -0.38), (0.4, 0.0, 0.9),
                         r_elbow=(-0.5, 0.6, -0.8), l_elbow=(-0.2, -0.4, -1.0))
    move('Hold_SMG', 'the submachine gun held: aimed with the stock in the shoulder, and low and ready', mode='hold', aim=1.0, ready='arms',
         lefthand='SMG', hold_frames=[Pose(**merge(standing, arms_down, smg_aim)), Pose(**merge(standing, arms_down, smg_ready))])

    shotgun_aim = gun_pose('Shotgun', (36.0, 11.0, 139.0), chest=(40.0, -10.0, 0.0), head=(-36.0, -6.0, 10.0),
                           r_elbow=(-0.1, 0.8, -0.7), l_elbow=(0.0, -0.3, -1.0))
    shotgun_ready = gun_pose('Shotgun', (16.0, 14.0, 110.0), (0.35, -0.55, 0.76), (1.0, 0.2, 0.0),
                             r_elbow=(-0.8, 0.6, -0.4), l_elbow=(0.0, -0.6, -1.0))
    move('Hold_Shotgun', 'the shotgun held: aimed with the stock in the shoulder, and low and ready', mode='hold', aim=1.0, ready='arms',
         lefthand='Shotgun', hold_frames=[Pose(**merge(standing, arms_down, shotgun_aim)), Pose(**merge(standing, arms_down, shotgun_ready))])

    rocket_aim = gun_pose('Rocket', (26.0, 15.0, 144.0), chest=(8.0, -3.0, 0.0), head=(-8.0, -6.0, 14.0),
                          r_elbow=(0.0, 1.0, -0.5), l_elbow=(0.0, -0.4, -1.0))
    # (carried on the shoulder too, its nose down: held any lower the tube would go through whoever carries it)
    rocket_ready = gun_pose('Rocket', (22.0, 17.0, 139.0), (0.966, -0.05, -0.26), (0.26, 0.0, 0.966), chest=(4.0, -1.0, 0.0),
                            head=(-4.0, -3.0, 4.0), r_elbow=(-0.1, 1.0, -0.7), l_elbow=(-0.1, -0.4, -1.0))
    move('Hold_Rocket', 'the rocket launcher held: on the shoulder, aimed through its sight, and carried there with its nose down', mode='hold', aim=1.0,
         ready='arms', lefthand='Rocket',
         hold_frames=[Pose(**merge(standing, arms_down, rocket_aim)), Pose(**merge(standing, arms_down, rocket_ready))])

    knife_aim = merge(held((32.0, 14.0, 124.0), (1.0, -0.1, 0.3), (0.0, 0.0, 1.0)), chest=(10.0, -5.0, 0.0), head=(-10.0, -2.0, 0.0),
                      r_elbow=(-0.4, 0.6, -1.0), l_hand=(30.0, -10.0, 134.0), l_dir=(0.3, 0.1, 1.0), l_side=(-1.0, 0.0, 0.0),
                      l_elbow=(0.0, -0.4, -1.0))
    knife_ready = merge(held((12.0, 22.0, 97.0), (0.5, 0.0, -0.85), (0.85, 0.0, 0.5)), r_elbow=(-1.0, 0.3, 0.0))
    move('Hold_Knife', 'the knife held: up and ready to fight, and low at the side', mode='hold', aim=0.3, ready='right',
         hold_frames=[Pose(**merge(standing, arms_down, knife_aim)), Pose(**merge(standing, arms_down, knife_ready))])

    move('Hold_Fists', 'the fists up, ready to fight (while aiming with no weapon)', mode='hold', aim=0.0, ready='none',
         hold_frames=[Pose(**merge(standing, fists_up, chest=(20.0, -5.0, 0.0), head=(-20.0, -4.0, 0.0)))])

    # Someone held in front as a shield (30 cm ahead: the game stands them there): the left arm round their neck.
    choke = dict(l_hand=(36.0, 9.0, 146.0), l_dir=(0.15, 1.0, 0.1), l_side=(0.0, 0.0, 1.0), l_elbow=(0.2, -1.0, -0.3),
                 head=(8.0, -5.0, 0.0))
    hold_of('Pistol')
    hostage_aim = merge(choke, held((44.0, 26.0, 146.0)), r_elbow=(-0.2, 0.8, -1.0))
    hostage_head = merge(choke, held((18.0, 20.0, 161.0), (14.0, -12.0, 6.0), (0.0, 0.0, 1.0)), r_elbow=(-0.3, 1.0, -0.6))
    move('Hold_HostagePistol', 'someone held round the neck: the pistol aimed past them, or at their head', mode='hold', aim=0.0,
         ready='arms', hold_frames=[Pose(**merge(standing, arms_down, hostage_aim)), Pose(**merge(standing, arms_down, hostage_head))])
    hold_of('Knife')
    hostage_knife = merge(choke, held((40.0, 17.0, 148.0), (0.0, -1.0, 0.0), (1.0, 0.0, 0.0)), r_elbow=(-0.3, 1.0, -0.6))
    move('Hold_HostageKnife', 'someone held round the neck, the knife at their throat', mode='hold', aim=0.0, ready='arms',
         hold_frames=[Pose(**merge(standing, arms_down, hostage_knife)), Pose(**merge(standing, arms_down, hostage_knife))])
    hostage_hands = merge(choke, r_hand=(30.0, 16.0, 136.0), r_dir=(0.6, -0.2, 0.75), r_side=(-0.3, -1.0, 0.0), r_elbow=(-0.3, 1.0, -0.8))
    move('Hold_HostageHands', 'someone held round the neck, the right hand gripping their arm', mode='hold', aim=0.0, ready='arms',
         hold_frames=[Pose(**merge(standing, arms_down, hostage_hands)), Pose(**merge(standing, arms_down, hostage_hands))])

    # ================================================================================================================ drawing a weapon
    up = merge(standing, arms_down)

    def rest(pose):
        """a hold's frame as an upper-body move ends: the chest and the head as they stand"""
        return merge(pose, chest=(0.0, 0.0, 0.0), head=(0.0, 0.0, 0.0))

    hold_of('Pistol')
    move('EquipPistol_Draw', 'the pistol drawn from the right hip', mode='upper', aim=0.0, keys=[
        k(0.0, **up),
        k(0.14, 'smooth', **held((-4.0, 23.0, 100.0), (0.1, 0.1, -1.0), (1.0, 0.0, 0.1)), r_elbow=(-1.0, 0.5, 0.3), head=(0.0, -10.0, 0.0)),
        k(0.28, 'in', **held((4.0, 22.0, 116.0), (0.4, 0.0, -0.9), (0.9, 0.0, 0.4)), r_elbow=(-1.0, 0.6, 0.0), head=(0.0, -4.0, 0.0)),
        k(0.40, 'out', **held((16.0, 21.0, 108.0), (0.9, -0.05, -0.4), (0.4, 0.0, 0.9))),
        k(0.56, 'smooth', **rest(pistol_ready)),
    ])
    hold_of('SMG')
    move('EquipRifle_Sling', 'the submachine gun swung up off its sling at the right side', mode='upper', aim=0.0, keys=[
        k(0.0, **up),
        k(0.15, 'smooth', **held((6.0, 25.0, 102.0), (0.15, 0.0, -1.0), (1.0, 0.0, 0.15)), r_elbow=(-1.0, 0.5, 0.0), head=(5.0, -10.0, 0.0)),
        k(0.36, 'out', **gun_pose('SMG', (18.0, 16.0, 120.0), (0.75, -0.1, -0.35), (0.35, 0.0, 0.9), two=False), r_elbow=(-0.8, 0.6, -0.3),
          l_hand=(30.0, -6.0, 116.0), l_dir=(0.6, 0.6, 0.3), l_side=(0.0, 0.0, 1.0), l_elbow=(-0.3, -0.6, -1.0)),
        k(0.60, 'smooth', **rest(smg_ready)),
    ])
    hold_of('Shotgun')
    move('EquipShotgun_Back', 'the shotgun pulled from the back, over the right shoulder and down into both hands', mode='upper', aim=0.0, keys=[
        k(0.0, **up),
        k(0.18, 'smooth', **held((-6.0, 18.0, 170.0), (-0.2, -0.3, 0.93), (-1.0, 0.0, -0.2)), r_elbow=(0.3, 1.0, 0.6),
          chest=(-10.0, 0.0, 0.0), head=(10.0, 0.0, 0.0)),
        k(0.38, 'smooth', **held((14.0, 20.0, 166.0), (0.4, -0.2, 0.9), (-0.9, 0.0, 0.4)), r_elbow=(0.0, 1.0, 0.3)),
        k(0.54, 'out', **gun_pose('Shotgun', (22.0, 15.0, 124.0), (0.6, -0.45, 0.65), (0.75, 0.2, -0.4)), r_elbow=(-0.6, 0.8, -0.4),
          l_elbow=(0.0, -0.6, -1.0)),
        k(0.76, 'smooth', **rest(shotgun_ready)),
    ])
    hold_of('Rocket')
    move('EquipRocket_Back', 'the rocket launcher pulled from the back, over the right shoulder and down into both hands', mode='upper', aim=0.0,
         keys=[
             k(0.0, **up),
             k(0.20, 'smooth', **held((-4.0, 20.0, 168.0), (-0.3, -0.2, 0.93), (-1.0, 0.0, -0.3)), r_elbow=(0.3, 1.0, 0.6),
               chest=(-10.0, 0.0, 0.0), head=(10.0, 0.0, 0.0)),
             k(0.42, 'smooth', **held((14.0, 22.0, 160.0), (0.5, -0.1, 0.85), (-0.85, 0.0, 0.5)), r_elbow=(0.0, 1.0, 0.3)),
             k(0.58, 'out', **gun_pose('Rocket', (22.0, 19.0, 122.0), (0.95, -0.1, 0.25), (-0.25, 0.0, 1.0)), r_elbow=(-0.5, 0.8, -0.4)),
             k(0.80, 'smooth', **rest(rocket_ready)),
         ])
    hold_of('Knife')
    move('EquipKnife_Draw', 'the knife drawn from the belt', mode='upper', aim=0.0, keys=[
        k(0.0, **up),
        k(0.13, 'smooth', **held((6.0, 8.0, 100.0), (0.0, 0.2, -1.0), (1.0, 0.0, 0.0)), r_elbow=(-1.0, 0.8, 0.0), head=(0.0, -12.0, 0.0)),
        k(0.26, 'out', **held((20.0, 18.0, 112.0), (0.8, 0.0, 0.3), (-0.3, 0.0, 1.0)), r_elbow=(-0.8, 0.6, -0.2)),
        k(0.42, 'smooth', **rest(knife_ready)),
    ])

    # ================================================================================================================ reloading
    # Each as long as the game's reload (the game stretches it to fit if that changes): the gun brought in, the old magazine out, a new
    # one in from the belt, the gun made ready, and back to the aim.
    hold_of('Pistol')
    def pistol_at(palm, barrel, top, spot, knuckles, side, **more):
        return merge(held(palm, barrel, top), left_at(spot, knuckles, side, palm, barrel, top), **more)

    p_in = ((26.0, 6.0, 130.0), (0.9, -0.35, 0.25), (-0.1, -0.5, 0.85))
    move('ReloadPistol_Mag', 'the pistol reloaded: the magazine dropped, a new one from the belt, the slide racked', mode='upper', aim=0.0,
         keys=[
             k(0.0, **merge(up, rest(pistol_low))),
             k(0.15, 'smooth', **pistol_at(*p_in, (-2.0, -3.5, -3.0), (0.3, 0.5, 0.8), (1.0, 0.0, 0.0), r_elbow=(-0.4, 0.8, -1.0),
                                          l_elbow=(-0.3, -0.6, -1.0), head=(0.0, -12.0, 0.0))),
             k(0.30, 'smooth', **held(*p_in), l_hand=(2.0, -21.0, 104.0), l_dir=(0.1, 0.1, -1.0), l_side=(1.0, 0.0, 0.0),
               l_elbow=(-1.0, -0.4, 0.0)),
             k(0.40, 'linear', l_hand=(0.0, -21.0, 100.0)),
             k(0.58, 'smooth', **left_at((-4.0, 0.0, -14.0), (0.25, 0.0, 1.0), (1.0, 0.0, 0.0), *p_in), l_elbow=(-0.3, -0.6, -1.0)),
             k(0.70, 'snap', **left_at((-4.0, 0.0, -10.5), (0.25, 0.0, 1.0), (1.0, 0.0, 0.0), *p_in)),
             k(0.86, 'smooth', **left_at((1.0, -1.0, 8.0), (0.0, 1.0, -0.3), (1.0, 0.0, 0.0), *p_in), l_elbow=(-0.2, -1.0, 0.0)),
             k(1.00, 'snap', **left_at((-6.0, -1.0, 8.0), (0.0, 1.0, -0.3), (1.0, 0.0, 0.0), *p_in)),
             k(1.08, 'out', l_hand=(14.0, -14.0, 132.0), l_dir=(0.3, 0.3, 0.9)),
             k(1.40, 'smooth', **rest(pistol_low)),
         ])

    hold_of('SMG')
    s_in = ((24.0, 8.0, 130.0), (0.92, -0.3, 0.2), (-0.15, -0.5, 0.85))
    move('ReloadRifle_Mag', 'the submachine gun reloaded: the magazine out, a new one in, the handle pulled back', mode='upper', aim=0.0, keys=[
        k(0.0, **merge(up, rest(smg_ready))),
        k(0.18, 'smooth', **held(*s_in), **left_at((11.0, -2.5, -6.0), (0.1, 1.0, 0.1), (0.0, 0.0, 1.0), *s_in), r_elbow=(-0.4, 0.8, -1.0),
          l_elbow=(-0.3, -0.6, -1.0), head=(0.0, -14.0, 0.0)),
        k(0.36, 'smooth', **left_at((11.0, -2.5, -17.0), (0.1, 1.0, 0.1), (0.0, 0.0, 1.0), *s_in)),
        k(0.56, 'smooth', l_hand=(8.0, -14.0, 110.0), l_dir=(0.2, 0.2, -1.0), l_side=(1.0, 0.0, 0.0), l_elbow=(-1.0, -0.4, 0.0)),
        k(0.66, 'linear', l_hand=(6.0, -14.0, 106.0)),
        k(0.88, 'smooth', **left_at((11.0, -2.5, -18.0), (0.1, 1.0, 0.1), (0.0, 0.0, 1.0), *s_in), l_elbow=(-0.3, -0.6, -1.0)),
        k(1.06, 'snap', **left_at((11.0, -2.5, -7.0), (0.1, 1.0, 0.1), (0.0, 0.0, 1.0), *s_in)),
        k(1.26, 'smooth', **left_at((17.0, -4.0, 8.0), (0.0, 0.7, 0.7), (1.0, 0.0, 0.0), *s_in), l_elbow=(-0.2, -1.0, -0.2)),
        k(1.40, 'snap', **left_at((10.0, -4.0, 8.0), (0.0, 0.7, 0.7), (1.0, 0.0, 0.0), *s_in)),
        k(1.50, 'snap', **left_at((17.0, -4.0, 9.0), (0.0, 0.7, 0.7), (1.0, 0.0, 0.0), *s_in)),
        k(1.90, 'smooth', **rest(smg_ready)),
    ])

    hold_of('Shotgun')
    g_in = ((30.0, 12.0, 126.0), (0.95, -0.25, 0.15), (0.0, 0.6, 0.8))
    port = ((9.0, -1.0, 0.5), (1.0, 0.0, 0.3), (0.0, 0.0, 1.0))
    pushed = ((14.0, -1.0, 1.5), (1.0, 0.0, 0.3), (0.0, 0.0, 1.0))
    belt = dict(l_hand=(4.0, -17.0, 106.0), l_dir=(0.2, 0.1, -1.0), l_side=(1.0, 0.0, 0.0), l_elbow=(-1.0, -0.4, 0.0))
    shells = [k(0.0, **merge(up, rest(shotgun_ready))),
              k(0.20, 'smooth', **held(*g_in), **belt, r_elbow=(-0.5, 0.8, -0.8), head=(0.0, -16.0, 0.0))]
    t = 0.20
    for _ in range(3):
        shells += [k(t + 0.18, 'smooth', **left_at(*port, *g_in), l_elbow=(-0.3, -0.8, -0.6)),
                   k(t + 0.28, 'snap', **left_at(*pushed, *g_in)),
                   k(t + 0.48, 'smooth', **belt)]
        t += 0.50
    shells += [k(1.86, 'smooth', **gun_pose('Shotgun', (24.0, 10.0, 124.0), (0.75, -0.45, 0.45), (0.0, 0.6, 0.8)), r_elbow=(-0.5, 0.8, -0.8),
                 l_elbow=(-0.1, -0.4, -1.0), head=(0.0, -8.0, 0.0)),
               k(2.04, 'snap', **gun_pose('Shotgun', (24.0, 10.0, 124.0), (0.75, -0.45, 0.45), (0.0, 0.6, 0.8), slide=-7.0)),
               k(2.20, 'snap', **gun_pose('Shotgun', (24.0, 10.0, 124.0), (0.75, -0.45, 0.45), (0.0, 0.6, 0.8))),
               k(2.60, 'smooth', **rest(shotgun_ready))]
    move('ReloadShotgun_Shells', 'the shotgun reloaded: turned over, shells pushed in one at a time from the belt, then pumped', mode='upper',
         aim=0.0, keys=shells)

    hold_of('Rocket')
    r_in = ((16.0, 18.0, 112.0), (0.55, -0.15, 0.82), (-0.82, 0.0, 0.55))
    move('ReloadRocket_Tube', 'the rocket launcher reloaded: tipped up, a rocket from the back pushed into the front', mode='upper', aim=0.0,
         keys=[
             k(0.0, **merge(up, rest(rocket_ready))),
             k(0.25, 'smooth', **held(*r_in), r_elbow=(-0.8, 0.6, -0.3), head=(0.0, 5.0, 0.0),
               l_hand=(10.0, -18.0, 130.0), l_dir=(0.2, 0.0, 1.0), l_side=(1.0, 0.0, 0.0), l_elbow=(0.0, -1.0, -0.6)),
             k(0.55, 'smooth', l_hand=(-12.0, -14.0, 160.0), l_dir=(-0.3, 0.2, 1.0), l_elbow=(0.3, -1.0, 0.4), head=(-15.0, 0.0, -5.0)),
             k(0.66, 'linear', l_hand=(-14.0, -12.0, 164.0)),
             k(0.98, 'smooth', **left_at((58.0, 0.0, 11.0), (-1.0, 0.0, 0.0), (0.0, 0.0, 1.0), *r_in), l_elbow=(0.0, -1.0, -0.3),
               head=(0.0, 12.0, 0.0)),
             k(1.24, 'smooth', **left_at((51.0, 0.0, 11.0), (-1.0, 0.0, 0.0), (0.0, 0.0, 1.0), *r_in)),
             k(1.32, 'linear', **left_at((51.0, 0.0, 11.0), (-1.0, 0.0, 0.0), (0.0, 0.0, 1.0), *r_in)),
             k(1.60, 'smooth', **left_on('Rocket', *r_in), l_elbow=(-0.2, -0.5, -1.0), head=(0.0, 0.0, 0.0)),
             k(2.20, 'smooth', **rest(rocket_ready)),
         ])

    # ================================================================================================================ firing
    # Only the guns that do something between shots: the pump, and the launcher's blast. (Every shot also kicks the gun up: the game does
    # that itself.)
    def turned_up(palm, deg, back=0.0, lift=0.0):
        """a gun aimed level at palm, its muzzle turned up deg degrees, the palm pushed back and up"""
        import math
        a = math.radians(deg)
        return (palm[0] - back, palm[1], palm[2] + lift), (math.cos(a), 0.0, math.sin(a)), (-math.sin(a), 0.0, math.cos(a))

    sg = (36.0, 11.0, 139.0)
    move('FireShotgun_Pump', 'a shotgun shot: the kick up and back, then the pump worked', mode='upper', aim=1.0, keys=[
        k(0.0, **merge(up, shotgun_aim)),
        k(0.05, 'snap', **gun_pose('Shotgun', *turned_up(sg, 16.0, 5.0, 4.0)), chest=(40.0, -2.0, 0.0), head=(-36.0, 2.0, 10.0)),
        k(0.20, 'out', **gun_pose('Shotgun', *turned_up(sg, 4.0, 1.0, 1.0)), chest=(40.0, -8.0, 0.0), head=(-36.0, -4.0, 10.0)),
        k(0.32, 'snap', **gun_pose('Shotgun', *turned_up(sg, 2.0), slide=-7.0)),
        k(0.44, 'snap', **gun_pose('Shotgun', *turned_up(sg, 1.0))),
        k(0.62, 'smooth', **gun_pose('Shotgun', sg), chest=(40.0, -10.0, 0.0), head=(-36.0, -6.0, 10.0)),
        k(0.85, 'linear', **gun_pose('Shotgun', sg)),
    ])
    rk = (26.0, 15.0, 144.0)
    move('FireRocket_Blast', 'a rocket fired: the whole upper body rocked back by the blast', mode='upper', aim=1.0, keys=[
        k(0.0, **merge(up, rocket_aim)),
        k(0.06, 'snap', **gun_pose('Rocket', *turned_up(rk, 9.0, 6.0, 3.0)), chest=(8.0, 6.0, 0.0), head=(-8.0, 6.0, 18.0)),
        k(0.36, 'out', **gun_pose('Rocket', *turned_up(rk, 3.0, 2.0, 1.0)), chest=(8.0, 0.0, 0.0), head=(-8.0, -3.0, 14.0)),
        k(0.70, 'smooth', **gun_pose('Rocket', rk), chest=(8.0, -3.0, 0.0), head=(-8.0, -6.0, 14.0)),
        k(1.00, 'linear', **gun_pose('Rocket', rk)),
    ])

    # ================================================================================================================ grenades
    # Thrown with the left hand (the right one keeps whatever it holds, low at the side).
    hold_of('Pistol')
    side_carry = merge(held((14.0, 22.0, 100.0), (0.75, -0.05, -0.65), (0.65, 0.0, 0.75)), r_elbow=(-1.0, 0.4, 0.0))
    throw_base = merge(up, side_carry)
    move('Throw_Overhand', 'a grenade thrown overarm with the left hand', mode='upper', aim=0.6, keys=[
        k(0.0, **throw_base),
        k(0.30, 'smooth', chest=(-30.0, 10.0, -6.0), head=(30.0, -5.0, 5.0),
          l_hand=(-22.0, -26.0, 162.0), l_dir=(-0.3, -0.2, 1.0), l_side=(-1.0, 0.0, 0.0), l_elbow=(-0.3, -1.0, 0.3)),
        k(0.42, 'snap', chest=(25.0, -10.0, 4.0), head=(-25.0, 0.0, 0.0),
          l_hand=(48.0, -6.0, 156.0), l_dir=(1.0, 0.0, 0.2), l_side=(0.0, 1.0, 0.0), l_elbow=(0.0, -1.0, -0.3)),
        k(0.56, 'out', chest=(30.0, -18.0, 4.0), head=(-30.0, 8.0, 0.0),
          l_hand=(30.0, 12.0, 114.0), l_dir=(0.4, 0.4, -0.8), l_side=(0.0, 1.0, 0.0), l_elbow=(0.0, -1.0, 0.0)),
        k(0.80, 'smooth', **throw_base),
    ])
    move('Throw_Lob', 'a grenade lobbed high with the left hand', mode='upper', aim=0.6, keys=[
        k(0.0, **throw_base),
        k(0.28, 'smooth', chest=(-20.0, -10.0, -4.0), head=(20.0, 5.0, 0.0),
          l_hand=(-14.0, -28.0, 112.0), l_dir=(-0.4, -0.2, -0.9), l_side=(1.0, 0.0, 0.0), l_elbow=(0.0, -1.0, 0.0)),
        k(0.44, 'snap', chest=(10.0, 12.0, 2.0), head=(-10.0, 10.0, 0.0),
          l_hand=(36.0, -12.0, 170.0), l_dir=(0.5, 0.0, 0.85), l_side=(0.0, 1.0, 0.0), l_elbow=(0.0, -1.0, -0.4)),
        k(0.58, 'out', l_hand=(40.0, -10.0, 162.0), l_dir=(0.8, 0.0, 0.5)),
        k(0.86, 'smooth', **throw_base),
    ])
    move('Throw_Under', 'a grenade bowled along the ground with the left hand', mode='upper', aim=0.6, keys=[
        k(0.0, **throw_base),
        k(0.26, 'smooth', chest=(-25.0, -20.0, -6.0), head=(25.0, 10.0, 0.0),
          l_hand=(-26.0, -24.0, 104.0), l_dir=(-0.6, -0.1, -0.8), l_side=(1.0, 0.0, 0.0), l_elbow=(0.0, -1.0, 0.0)),
        k(0.42, 'snap', chest=(10.0, -25.0, 0.0), head=(-10.0, 15.0, 0.0),
          l_hand=(44.0, -12.0, 102.0), l_dir=(0.9, 0.0, -0.3), l_side=(0.0, 1.0, 0.0), l_elbow=(0.0, -1.0, 0.0)),
        k(0.56, 'out', l_hand=(46.0, -10.0, 118.0), l_dir=(0.9, 0.0, 0.3)),
        k(0.76, 'smooth', **throw_base),
    ])

    # ================================================================================================================ doors, and taking things
    # A door pushed open with the left hand (the right one keeps whatever it holds), or pulled open with an empty right one: the handle is
    # on the left going in and on the right coming out. The hand is on it by 0.25, and lets go as the body goes through.
    move('Door_Push', 'a door pushed open with the left hand', mode='upper', aim=0.0, keys=[
        k(0.0, **throw_base),
        k(0.25, 'smooth', chest=(8.0, -5.0, 0.0), head=(-14.0, -8.0, 0.0),
          l_hand=(43.0, -25.0, 113.0), l_dir=(0.85, -0.05, 0.45), l_side=(0.1, 1.0, 0.0), l_elbow=(-0.2, -0.7, -1.0)),
        k(0.40, 'smooth', chest=(9.0, -5.0, 0.0), head=(-12.0, -8.0, 0.0),
          l_hand=(43.0, -25.0, 109.0), l_dir=(0.9, -0.05, 0.3), l_side=(0.1, 0.8, 0.5), l_elbow=(-0.2, -0.8, -0.8)),
        k(0.85, 'smooth', chest=(18.0, -8.0, 0.0), head=(-16.0, 2.0, 0.0),
          l_hand=(51.0, -13.0, 123.0), l_dir=(0.75, 0.15, 0.7), l_side=(0.0, 1.0, 0.0), l_elbow=(-0.2, -0.9, -0.6)),
        k(1.15, 'linear', chest=(12.0, -6.0, 0.0), head=(-10.0, 1.0, 0.0),
          l_hand=(44.0, -24.0, 118.0), l_dir=(0.8, 0.0, 0.5), l_side=(0.0, 1.0, 0.0), l_elbow=(-0.3, -1.0, -0.6)),
        k(1.60, 'smooth', **throw_base),
    ])
    move('DoorPull_Handle', 'a door pulled open with the right hand', mode='upper', aim=0.0, keys=[
        k(0.0, **up),
        k(0.25, 'smooth', chest=(-8.0, -5.0, 0.0), head=(14.0, -8.0, 0.0),
          r_hand=(43.0, 25.0, 113.0), r_dir=(0.85, 0.05, 0.45), r_side=(0.1, -1.0, 0.0), r_elbow=(-0.2, 0.7, -1.0)),
        k(0.40, 'smooth', chest=(-9.0, -5.0, 0.0), head=(12.0, -8.0, 0.0),
          r_hand=(43.0, 25.0, 109.0), r_dir=(0.9, 0.05, 0.3), r_side=(0.1, -0.8, 0.5), r_elbow=(-0.2, 0.8, -0.8)),
        k(0.80, 'smooth', chest=(10.0, 0.0, 0.0), head=(-6.0, 0.0, 0.0),
          r_hand=(24.0, 38.0, 108.0), r_dir=(0.8, 0.3, 0.3), r_side=(0.1, -0.8, 0.5), r_elbow=(-1.0, 0.7, -0.2)),
        k(1.30, 'smooth', **up),
    ])
    move('Take_Grab', 'things picked up with the left hand and dropped into a bag at the side, twice', mode='upper', aim=0.0, keys=[
        k(0.0, **throw_base),
        k(0.28, 'smooth', chest=(12.0, -22.0, 0.0), head=(-8.0, -12.0, 0.0),
          l_hand=(43.0, -11.0, 102.0), l_dir=(0.85, 0.05, -0.5), l_side=(0.0, 1.0, 0.0), l_elbow=(-0.2, -1.0, 0.1)),
        k(0.38, 'smooth', chest=(12.0, -23.0, 0.0), head=(-8.0, -12.0, 0.0),
          l_hand=(43.0, -9.0, 99.0), l_dir=(0.7, 0.05, -0.7), l_side=(0.0, 1.0, 0.0), l_elbow=(-0.2, -1.0, 0.1)),
        k(0.72, 'smooth', chest=(-8.0, -12.0, 0.0), head=(-4.0, -14.0, 0.0),
          l_hand=(6.0, -27.0, 98.0), l_dir=(0.2, 0.1, -1.0), l_side=(1.0, 0.0, 0.0), l_elbow=(-1.0, -0.6, 0.0)),
        k(1.05, 'smooth', chest=(16.0, -24.0, 0.0), head=(-6.0, -12.0, 0.0),
          l_hand=(43.0, 2.0, 102.0), l_dir=(0.85, 0.15, -0.5), l_side=(0.0, 1.0, 0.0), l_elbow=(-0.2, -1.0, 0.1)),
        k(1.15, 'smooth', chest=(16.0, -25.0, 0.0), head=(-6.0, -12.0, 0.0),
          l_hand=(43.0, 3.0, 99.0), l_dir=(0.7, 0.15, -0.7), l_side=(0.0, 1.0, 0.0), l_elbow=(-0.2, -1.0, 0.1)),
        k(1.50, 'smooth', chest=(-8.0, -12.0, 0.0), head=(-4.0, -14.0, 0.0),
          l_hand=(6.0, -27.0, 98.0), l_dir=(0.2, 0.1, -1.0), l_side=(1.0, 0.0, 0.0), l_elbow=(-1.0, -0.6, 0.0)),
        k(1.85, 'smooth', **throw_base),
    ])

    # ================================================================================================================ hit
    # Flinches: the spine and the head only, so whatever the arms are doing (a gun aimed) goes with them.
    still = merge(up)
    for name, what, peak, t1, t2 in [
            ('Hit_Chest', 'hit in the chest: rocked back', dict(chest=(0.0, 14.0, 0.0), head=(0.0, 10.0, 0.0)), 0.06, 0.46),
            ('Hit_Head', 'hit in the head: it snaps back and away', dict(chest=(4.0, 6.0, -3.0), head=(15.0, 20.0, -10.0)), 0.05, 0.50),
            ('Hit_Gut', 'hit in the stomach: doubled over', dict(chest=(0.0, -22.0, 0.0), head=(0.0, -5.0, 0.0)), 0.08, 0.62),
            ('Hit_Left', 'hit on the left: turned and knocked to the left', dict(chest=(-16.0, 4.0, -8.0), head=(-8.0, 4.0, -6.0)), 0.06, 0.46),
            ('Hit_Right', 'hit on the right: turned and knocked to the right', dict(chest=(16.0, 4.0, 8.0), head=(8.0, 4.0, 6.0)), 0.06, 0.46)]:
        move(name, what, mode='torso', aim=0.0, keys=[
            k(0.0, **still),
            k(t1, 'snap', **peak),
            k(t1 + 0.06, 'linear', **peak),
            k(t2, 'smooth', chest=(0.0, 0.0, 0.0), head=(0.0, 0.0, 0.0)),
        ])

    # ================================================================================================================ walking and running
    # Cycles for the people the game puts in the street itself (the police on foot, a clerk): played round and round, as fast as they go.
    # The feet come from make_moves.gait: each on the floor going back exactly as fast as the body goes forward (no sliding), rolling
    # from the heel to the ball, then swung through to land again; the hips as high as the legs on the floor reach, a little bent.
    cycle_, gait, smooth, round_smooth = m.cycle, m.gait, m.smooth, m.round_smooth
    import math

    def going(name, what, period, stride, duty, heel0, strike, off, swing_up, swing_peak, give, lean, sway, turn, counter, roll,
              arm, bob, low_at):
        foot_at, hips_z = gait(stride, duty, heel0, strike, off, swing_up, swing_peak=swing_peak, give=give)
        n = int(round(period * m.FPS))
        # (the hips rise and fall twice a cycle, lowest at low_at (a walk: as the feet swap; a run: as the leg on the floor bends most), by
        # bob, as high as the legs on the floor let them be)
        raw = [hips_z(i / n) for i in range(n)]
        wave = [-math.cos(4 * math.pi * (i / n - low_at)) for i in range(n)]
        base = min(r - bob * w for r, w in zip(raw, wave)) - 0.5

        def at(p):
            return base + bob * -math.cos(4 * math.pi * (p - low_at))

        def fn(p):
            c, s = math.cos(2 * math.pi * p), math.sin(2 * math.pi * p)
            r_ankle, r_pitch, _ = foot_at(p, 1.0)
            l_ankle, l_pitch, _ = foot_at(p, -1.0)
            hz = at(p) - m.PELVIS_Z
            v = dict(hips=(-turn * c, lean[0], -roll * s), hips_at=(0.0, sway * s, hz),
                     chest=(turn * counter * c, lean[1], roll * 0.6 * s), head=(-turn * (counter - 1.0) * c, lean[2], 0.0),
                     r_foot=r_ankle, r_toes=(7.0, r_pitch), r_knee=(0.0, 0.0),
                     l_foot=l_ankle, l_toes=(-7.0, l_pitch), l_knee=(0.0, 0.0))
            # (the arms hang from the shoulders, which go up and down with the hips)
            v.update(arm(-c, 1.0, hz + 2.0))
            v.update(arm(c, -1.0, hz + 2.0))
            return v

        cycle_(name, what, period, fn, stride=stride)

    def walking_arm(a, side, drop):
        """an arm swung forward (a 1) or back (-1), hanging loose: the right (side 1) or the left (-1); drop: how far the shoulders are
        below standing"""
        s = 'r' if side > 0 else 'l'
        fwd = max(0.0, a)
        return {s + '_hand': (2.0 + 15.0 * a, (20.0 - 2.0 * a) * side, 93.0 + drop + 5.0 * fwd * fwd),
                s + '_dir': (0.12 + 0.3 * a, 0.1 * side, -1.0), s + '_side': (1.0, 0.0, 0.0), s + '_elbow': (-1.0, 0.15 * side, 0.0)}

    def running_arm(a, side, drop):
        """an arm swung in a run, the elbow bent near square: forward and up (a 1), or back by the hip (-1)"""
        s = 'r' if side > 0 else 'l'
        fwd = max(0.0, a)
        return {s + '_hand': (8.0 + 20.0 * a, (19.0 - 5.0 * fwd) * side, 114.0 + drop + 9.0 * a + 4.0 * fwd),
                s + '_dir': (0.75 + 0.2 * a, -0.25 * side, -0.25 + 0.55 * fwd), s + '_side': (0.0, 0.0, 1.0),
                s + '_elbow': (-1.0, 0.45 * side, -0.2)}

    going('Walk_Street', 'walking: heel to toe, the hips swaying and turning, the shoulders against them, the arms swinging loose',
          period=1.10, stride=136.0, duty=0.60, heel0=33.6, strike=15.0, off=-35.0, swing_up=7.0, swing_peak=0.40, give=0.97,
          lean=(-2.0, -1.0, 3.0), sway=2.0, turn=4.0, counter=1.8, roll=3.0, arm=walking_arm, bob=2.2, low_at=0.05)
    going('Run_Jog', 'running: landing on the middle of the foot, pushing off the ball, both feet off the floor between steps, the arms '
          'bent and pumping', period=0.72, stride=260.0, duty=0.36, heel0=27.0, strike=5.0, off=-45.0, swing_up=30.0, swing_peak=0.32,
          give=0.93, lean=(-6.0, -4.0, 10.0), sway=1.5, turn=7.0, counter=1.7, roll=3.0, arm=running_arm, bob=3.5, low_at=0.18)

    # ================================================================================================================ standing
    def breathing(p):
        """standing at ease: the chest rising and falling, the weight shifting a little from foot to foot, the head looking about"""
        c, s = math.cos(2 * math.pi * p), math.sin(2 * math.pi * p)
        breath = 0.5 - 0.5 * c
        v = merge(standing, arms_down)
        v.update(hips=(0.0, 0.0, -1.2 * s), hips_at=(0.0, 1.5 * s, -2.5), chest=(0.0, 1.0 * breath, 0.8 * s),
                 head=(6.0 * math.sin(4 * math.pi * p) * smooth(abs(s)), -1.0 * breath, 0.0),
                 r_hand=(5.0, 21.5, 93.0 + 0.8 * breath), l_hand=(5.0, -21.5, 93.0 + 0.8 * breath))
        return v

    cycle_('Idle_Stand', 'standing at ease, breathing, the weight shifting, looking about', 4.0, breathing)

    def at_counter(p):
        """behind a counter: both hands on it, leaning on them a little, looking up and about now and then"""
        c, s = math.cos(2 * math.pi * p), math.sin(2 * math.pi * p)
        breath = 0.5 - 0.5 * math.cos(4 * math.pi * p)
        v = merge(standing)
        v.update(hips=(0.0, -3.0, 0.0), hips_at=(-2.0, 1.0 * s, -3.0), chest=(0.0, -8.0 + 1.0 * breath, 0.0),
                 head=(12.0 * s, 4.0 + 6.0 * smooth(max(0.0, c)), 0.0),
                 r_hand=(32.0, 22.0, 99.0), r_dir=(1.0, 0.05, -0.15), r_side=(0.0, -1.0, 0.0), r_elbow=(-0.6, 1.0, 0.0),
                 l_hand=(32.0, -22.0, 99.0), l_dir=(1.0, -0.05, -0.15), l_side=(0.0, 1.0, 0.0), l_elbow=(-0.6, -1.0, 0.0))
        return v

    cycle_('Idle_Counter', 'behind a counter, the hands on it, looking about', 6.0, at_counter)

    # ---- people with nothing to do with you: customers, a guard, someone at a desk
    def look_about(p, wide, up=0.0):
        """the head going to one side for a while, back, and to the other (nobody's goes round and round)"""
        a = smooth(min(1.0, max(0.0, math.sin(2 * math.pi * p) * 1.8))) - 0.7 * smooth(min(1.0, max(0.0, -math.sin(2 * math.pi * p + 0.5) * 2.2)))
        return (wide * a, up - 2.0 * abs(a), 0.0)

    def clasped(p):
        """standing with the hands together in front, the weight going from one foot to the other"""
        s = math.sin(2 * math.pi * p)
        breath = 0.5 - 0.5 * math.cos(6 * math.pi * p)
        v = merge(standing)
        v.update(hips=(2.0 * s, 0.0, -2.2 * s), hips_at=(0.0, 3.0 * s, -3.0), chest=(-1.5 * s, 1.0 * breath, 1.8 * s), head=look_about(p, 22.0),
                 l_foot=(1.0, -13.0, 9.0), l_toes=(-13.0, 0.0), r_foot=(-1.0, 13.0, 9.0), r_toes=(14.0, 0.0),
                 r_hand=(20.0, 5.0 + 1.5 * s, 94.0 + 0.6 * breath), r_dir=(0.22, -0.72, -0.66), r_side=(0.55, -0.35, 0.75), r_elbow=(-0.55, 1.0, -0.1),
                 l_hand=(17.5, -6.5 + 1.5 * s, 95.0 + 0.6 * breath), l_dir=(0.22, 0.72, -0.66), l_side=(0.55, 0.35, 0.75), l_elbow=(-0.55, -1.0, -0.1))
        return v

    cycle_('Idle_Clasp', 'standing with the hands together in front, waiting, looking about', 9.0, clasped)

    def browsing(p):
        """at a glass case: bent to it a little, a hand on its edge, the eyes going along what lies there and back, then a look up"""
        up = smooth(max(0.0, min(1.0, (p - 0.80) / 0.05))) * (1.0 - smooth(max(0.0, min(1.0, (p - 0.94) / 0.05))))
        a = math.sin(2 * math.pi * p / 0.80) if p < 0.80 else 0.0
        s = math.sin(2 * math.pi * p)
        breath = 0.5 - 0.5 * math.cos(6 * math.pi * p)
        v = merge(standing, arms_down)
        v.update(hips=(1.5 * a, -5.0, 1.2 * s), hips_at=(-4.0, 1.8 * s, -3.0), chest=(5.0 * a, -13.0 + 6.0 * up + 0.8 * breath, 0.0), head=(17.0 * a, -20.0 + 24.0 * up, 0.0),
                 l_foot=(-4.0, -13.0, 9.0), l_toes=(-14.0, 0.0), r_foot=(5.0, 12.0, 9.0), r_toes=(10.0, 0.0),
                 r_hand=(35.0, 19.0, 114.6), r_dir=(0.96, -0.22, -0.16), r_side=(-0.2, -0.97, 0.0), r_elbow=(-0.6, 1.0, -0.3),
                 l_hand=(9.0, -21.0, 91.5 + 0.6 * breath))
        return v

    cycle_('Idle_Browse', 'at a glass case, a hand on its edge, looking along what is in it, a look up now and then', 10.0, browsing)

    def thinking(p):
        """making up their mind: an arm across, the other hand by the chin, the weight on one leg, the head a little to one side"""
        s = math.sin(2 * math.pi * p)
        breath = 0.5 - 0.5 * math.cos(6 * math.pi * p)
        nod = 3.0 * math.sin(4 * math.pi * p) * smooth(abs(s))
        v = merge(standing)
        v.update(hips=(4.0, 0.0, -2.5), hips_at=(0.0, 3.5 + 0.8 * s, -3.0), chest=(-3.0 + 1.0 * s, -3.0 + 1.0 * breath, 2.0), head=(9.0 * s, -9.0 + nod, 4.0),
                 l_foot=(5.0, -14.0, 9.0), l_toes=(-20.0, 0.0), r_foot=(-1.0, 12.0, 9.0), r_toes=(8.0, 0.0),
                 l_hand=(22.0, 9.0, 113.0 + 0.6 * breath), l_dir=(0.05, 0.98, 0.10), l_side=(0.35, 0.05, 0.93), l_elbow=(-0.3, -1.0, -0.4),
                 r_hand=(18.5, 7.0, 146.0 + 0.6 * breath), r_dir=(-0.42, -0.30, 0.86), r_side=(-0.80, 0.42, -0.30), r_elbow=(0.5, 0.75, -1.0))
        return v

    cycle_('Idle_Think', 'an arm across, the other hand by the chin, making up their mind', 8.0, thinking)

    def writing(p):
        """at a high desk: bent over it a little, one hand flat on the paper, the other writing along the lines, a look up at the end"""
        up = smooth(max(0.0, min(1.0, (p - 0.78) / 0.06))) * (1.0 - smooth(max(0.0, min(1.0, (p - 0.93) / 0.06))))
        line = (p / 0.78 * 4.0) % 1.0 if p < 0.78 else 0.0
        across = (line / 0.88 if line < 0.88 else (1.0 - line) / 0.12) if p < 0.78 else 0.0
        jot = math.sin(2 * math.pi * 26 * p) * (1.0 if p < 0.78 and line < 0.88 else 0.0)
        v = merge(standing)
        v.update(hips=(0.0, -4.0, 1.5), hips_at=(-3.0, 1.0, -3.5), chest=(4.0, -13.0 + 5.0 * up, 0.0), head=(-4.0 + 26.0 * up, -26.0 + 27.0 * up, 0.0),
                 l_foot=(6.0, -12.0, 9.0), l_toes=(-10.0, 0.0), r_foot=(-7.0, 12.0, 9.0), r_toes=(12.0, 0.0),
                 r_hand=(29.0 + 0.5 * jot, 9.0 + 6.0 * across, 111.0 + 0.4 * jot), r_dir=(0.80, -0.50, -0.34), r_side=(0.25, -0.60, 0.76), r_elbow=(-0.5, 1.0, -0.35),
                 l_hand=(26.0, -15.0, 109.0), l_dir=(0.72, 0.68, -0.12), l_side=(0.66, -0.72, 0.1), l_elbow=(-0.5, -1.0, -0.3))
        return v

    cycle_('Idle_Write', 'writing at a high desk, a look up now and then', 10.0, writing)

    def seated(p):
        """sitting back, the hands on the legs, looking about (the game puts the feet on the floor, and so the hips at a seat's height)"""
        s = math.sin(2 * math.pi * p)
        breath = 0.5 - 0.5 * math.cos(6 * math.pi * p)
        v = merge(standing)
        v.update(hips=(0.0, 9.0, 0.0), hips_at=(0.0, 0.0, -40.0), chest=(1.5 * s, -5.0 + 1.0 * breath, 0.0), head=look_about(p, 28.0, -5.0),
                 l_foot=(44.0, -14.0, 9.0), l_toes=(-9.0, 0.0), l_knee=(0.0, 60.0), r_foot=(39.0, 15.0, 9.0), r_toes=(12.0, 0.0), r_knee=(0.0, 60.0),
                 r_hand=(26.0, 13.0, 68.5), r_dir=(0.88, -0.32, -0.22), r_side=(-0.25, -0.86, 0.3), r_elbow=(-0.7, 0.9, -0.2),
                 l_hand=(28.0, -11.5, 68.5), l_dir=(0.88, 0.32, -0.22), l_side=(-0.25, 0.86, 0.3), l_elbow=(-0.7, -0.9, -0.2))
        return v

    cycle_('Sit_Wait', 'sitting back on a seat, the hands on the legs, looking about', 11.0, seated)

    def typing(p):
        """at a desk: upright on a chair, both hands on the keys, reading the screen, now and then a look at the papers beside it"""
        aside = smooth(max(0.0, min(1.0, (p - 0.62) / 0.05))) * (1.0 - smooth(max(0.0, min(1.0, (p - 0.86) / 0.05))))
        tap = 1.0 - aside
        a, b = math.sin(2 * math.pi * 41 * p) * tap, math.sin(2 * math.pi * 33 * p + 1.0) * tap
        breath = 0.5 - 0.5 * math.cos(6 * math.pi * p)
        v = merge(standing)
        v.update(hips=(0.0, 1.0, 0.0), hips_at=(0.0, 0.0, -38.0), chest=(6.0 * aside, -6.0 + 1.0 * breath, 0.0), head=(24.0 * aside, -9.0 - 14.0 * aside, 0.0),
                 l_foot=(36.0, -13.0, 9.0), l_toes=(-8.0, 0.0), l_knee=(0.0, 60.0), r_foot=(30.0, 14.0, 9.0), r_toes=(10.0, 0.0), r_knee=(0.0, 60.0),
                 r_hand=(33.0, 10.0 + 8.0 * aside, 84.5 + 0.35 * a), r_dir=(0.95, -0.22, -0.20 + 0.04 * a), r_side=(-0.12, -0.96, 0.2), r_elbow=(-0.6, 0.8, -0.6),
                 l_hand=(33.0, -10.0, 84.5 + 0.35 * b), l_dir=(0.95, 0.22, -0.20 + 0.04 * b), l_side=(-0.12, 0.96, 0.2), l_elbow=(-0.6, -0.8, -0.6))
        return v

    cycle_('Sit_Type', 'at a desk, typing, reading the screen, a look at the papers beside it', 9.0, typing)

    def hands_up(p):
        """the hands up by the head, palms out, shaking a little (the upper body only)"""
        shake = 0.8 * math.sin(2 * math.pi * 3 * p)
        v = merge(standing)
        v.update(chest=(0.0, -4.0, 0.0), head=(0.0, -10.0 + shake, 0.0),
                 r_hand=(10.0, 30.0, 158.0 + shake), r_dir=(0.1, 0.1, 1.0), r_side=(0.0, -1.0, 0.0), r_elbow=(0.0, 1.0, -0.6),
                 l_hand=(10.0, -30.0, 158.0 - shake), l_dir=(0.1, -0.1, 1.0), l_side=(0.0, 1.0, 0.0), l_elbow=(0.0, -1.0, -0.6))
        return v

    cycle_('HandsUp_Scared', 'hands up, palms out, shaking: someone held up', 1.0, hands_up, mode='upper')
