"""Surface marks for the single full-court Solana albedo, in metres."""
import numpy as np


def clay_tracks(x, y):
    # A sole moves a few centimetres when landing and much further on a
    # slide. Mix compact toe/heel strikes with tapered grooves and ridges.
    # A private seed keeps the hard and grass bake reproducible.
    rng = np.random.default_rng(22392)
    h, w = y.size, x.size
    wear = np.zeros((h, w), dtype=np.float32)

    def pad(cx, cy, angle, length, strength, slip):
        radius = length * .56 + .155
        i, j = round(w * (cx / 23.9 + .5)), round(h * (cy / 37.8 + .5))
        sx, sy = int(radius * w / 23.9) + 1, int(radius * h / 37.8) + 1
        if i < sx or j < sy or i + sx >= w or j + sy >= h:
            return
        a, b = slice(i - sx, i + sx), slice(j - sy, j + sy)
        dx, dy = x[:, a] - cx, y[b, :] - cy
        c, s = np.cos(angle), np.sin(angle)
        along = c * dx + s * dy
        u = along / (.5 * length)
        across = dy * c - dx * s + rng.uniform(-.029, .029) * u**2
        v = across / (.059 if slip else .055)
        if slip:
            # Powder picks up ahead of the sliding shoe. The toe draws
            # a second, broken groove as it turns across the line of play.
            r = np.exp(-3.2 * u**4)
            trough = np.exp(-1.3 * v**4) * (.83 + .17 * np.cos(242 * across))
            spill = np.exp(-11 * (np.abs(v) - 1.14)**2)
            ridge = np.exp(-39 * (u - .73)**2 - .75 * v**2)
            scrape = np.exp(-3 * u**2 - 12 * (v - 1.92 + .38 * u)**2)
            patch = r * (.83 * spill - trough) + 1.23 * ridge + .68 * scrape
        else:
            toe = np.exp(-19 * (u - .35)**4 - 1.57 * v**4)
            heel = np.exp(-15 * (u + .57)**2 - 2.65 * v**4)
            tread = .74 + .26 * np.cos(227 * along + 149 * np.abs(across))
            patch = (toe + .71 * heel) * tread
            patch -= .57 * np.exp(-4 * u**4 - 16 * (np.abs(v) - .96)**2)
        wear[b, a] += strength * patch

    for end in (-1, 1):
        for _ in range(155):
            # Correlated footprints along a little run, most of them near
            # the baseline and a few forward approaches off either wing.
            cx = rng.normal(0, 2.43)
            cy = rng.normal(13.16, 1.12)
            if rng.random() < .16:
                cy = rng.uniform(2.1, 11.55)
            sign = rng.choice([-1, 1])
            heading = rng.normal(0, .36)
            fresh = .24 + .94 * rng.random()**2
            for n in range(rng.integers(2, 7)):
                cx += sign * rng.uniform(.34, .82)
                cy += rng.uniform(-.21, .21) + .38 * np.sin(heading)
                angle = heading + rng.uniform(-1.43, 1.43)
                pad(cx, end * cy + .11 * (-1)**n, angle, rng.uniform(.26, .44),
                    fresh * rng.uniform(-.084, .294), False)
            if rng.random() < .39:
                pad(cx, end * cy, heading + (np.pi if sign < 0 else 0),
                    rng.uniform(.37, 1.63), fresh * rng.uniform(.079, .189), True)
    return np.clip(wear, -.24, .405)
