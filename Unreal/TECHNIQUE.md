# Break Point | Reading a swing

From setup, click a player name, choose **Nico Vale** and click **Strokes**.
The same viewer opens with **F4**. You can return to the player picker and
try another player without changing the match in progress.

## Watch the hand and the strings

1. Choose **Flat forehand**. Press **C** for a side view and **T** to trace
   the hand in teal and the string centre in orange.
2. Press **N** to freeze contact. Press **Left Shift + Left Arrow** twice to go back
   100 milliseconds. Advance one step at a time with **Right**. The hand
   starts moving forward while the racket head is still behind it.
3. Press **Space** to watch the exit. The free arm folds toward the chest.
   The hitting elbow rises and the racket wraps across the body. The eyes
   linger near impact before they pick up the outgoing ball.
4. Press **B** for **Two Shots**, then **N**. A flat drive still has
   forward spin. For topspin the orange path climbs more steeply. Compare
   the path angle, ball speed and spin on the two panels.
5. Press **F5** to clear the screen. Press it again to restore the panels.

In a comparison, the angle describes how the centre of the strings moves
relative to horizontal. A positive value means the racket is rising.
The game measures it from the positions one tick before and after the
frame you see. The ball leaves at a different angle. The game uses the
chosen shot, placement, timing, balance and player ratings for the launch.

## See how the body turns

In **F4**, use **T** with a single player. The **Body Turn** diagram
looks down from above with the net at the top, even when you orbit the
camera. The green line joins the shoulders and the blue line joins the
hips. The square on each line marks the racket side. Faded lines show
the previous 75 milliseconds of play.

Try a flat forehand. Press **N** and step back four times with **Shift +
Left**. Watch the blue line as you step forward. The hips open while the
shoulders still face the sideline. The longer green line then swings
past the blue one. On a wide ball, watch the same sequence over the
outside leg. Try the serve return to see a shorter turn.

Each number shows the turn from square to the net, to the player's
left (**L**) or right (**R**). If the shoulders face 23 degrees right
and the hips face 19 degrees left, the **Gap** is 42 degrees.
The gap stays small when the hips and shoulders move together. In a
recorded point, use **N**, **G**, then **T** to inspect the actual shot.

## Follow the drive through the ball

From setup choose **F4**, then **G** for **Impact Cam**. Start with a
single flat forehand. Clear the panels with **F5**. The camera moves
in at contact. Press **C** to keep the whole swing in view instead.
The automatic change of speed lets you see the order of the movement.
Use **V** for half, normal, double or quadruple playback speed.

1. Watch the rear leg push and the belt start to turn before the chest.
   The elbow comes through while the racket head is still trailing.
2. Press **C** to restore the close-up. Press **N** to stop on the ball.
   Step backward with **Left**, then forward with **Right**. Each step
   here advances one frame of the slowed sequence. The ball flattens
   against the strings, the bed bows, and the ball expands on release.
3. Press **Space**. As the racket gives, the fingers stay wrapped around
   the grip. The hitting arm continues forward before folding across
   the chest. Try the same sequence on a two-handed backhand and a drop.

Impact Cam uses the recorded launch, spin and player pose. The short
contact animation estimates a roughly five-millisecond load and release.
The game still judges the point from the original ball flight.

To see winners this way during matches, choose **F2 → Auto Replays →
Impact Cam**. The camera shows the approach, the contact patch, then the
finish. **Space** skips it. **R** pauses at the same moment in the full
point. **G** opens the shot controls and returns to the automatic replay.

## Watch the grip

In **F4**, choose a solo stroke and press **Q**, then **H**. Press
**N** to stop at impact. Use the arrows to step one match tick at a
time. The top right gives two speeds in km/h. The first tracks the
handle in the hitting hand, the second the centre of the strings.
Both include the player’s movement across the court. Neither changes
when you slow the replay. The ball’s launch speed appears below.

Try Vale’s topspin forehand. Step back four ticks, about 33 ms. The
handle and strings travel at similar speeds. As you step forward, the
handle slows while the strings accelerate. On Rios’s two-handed drive
both readings climb in the last four ticks. Press **H** again for the
player’s expression on that same frame. The wheel and mouse drag set
the magnification and orbit separately for each view.

## Compare backhands

Select **Nico Vale** against **Malik Dossou** in the player picker. Open
**F4**, choose **Backhand drive** with **W/S** and press **Tab**. Use
**C** for the front view, **T** for paths and **N** to pause at contact.
The clock is shared. Step backward to compare the footwork.

Vale steps onto his right foot and guides the throat of the racket
with his left hand. As the racket drops, the arms separate. His right
arm straightens into contact. The left
foot comes forward as the swing finishes. Dossou keeps both hands on the
grip and opens his chest earlier. Press **Tab** to return to one player.

The following sample comes from a standard test feed at a height of
1.06 metres. Values are rounded. The shoulder angle is the amount of turn
away from square to the net. Reach is measured from the hitting shoulder
to the centre of the grip. These describe the two game characters.

| Time relative to impact | Vale shoulder angle | Vale reach | Dossou shoulder angle | Dossou reach |
| --- | ---: | ---: | ---: | ---: |
| 200 ms before | 117° | 47 cm | 92° | 51 cm |
| 100 ms before | 100° | 53 cm | 73° | 37 cm |
| Contact | 48° | 65 cm | 6° | 57 cm |
| 100 ms after | 8° | 63 cm | 50° | 58 cm |

For the exact measurements, run `Tests/Run.cmd` and open
`Saved/MatchTests/Technique.csv`. Filter by player and stroke 2. Tick zero
is contact. Each tick spans 1/120 second. Use the absolute value of
`shoulderYaw` for the table. The `chestYaw` column tracks the rib cage.
The shoulder blades can travel a little farther as the arms reach.

Watch Dossou from the side as you advance through the last 100 ms.
Both hands pass in front of the shirt. On a short ball he can push
through the front leg and leave the court briefly. A low ball driven
straight at his forehand calls for a shorter swing with the racket head
below the hand.

## Try the serve and the return

Choose **Jonas Kern**. Compare the flat, kick, slice and mixed serves from
behind. Use **N**, then step back 14 ticks to see the low point of the
racket behind the shoulder. The elbow leads the hand. Move forward and
watch the racket come up in a single arc as the legs extend.
On the kick serve the racket travels more sharply across and up through
contact. In a match, move along the baseline with **A** and **D** before
starting the toss. Press **B** to settle with a bounce. Hold **H**, **J**,
**I** or **J + I** and release in the green zone. Step through a serve
from the side to see the tossing elbow fold in toward the ribs. As the
racket swings across, the free arm moves back and the rear leg lifts.
Watch how the lead knee flexes on landing.

Try three flat serves from the same spot in **Practice**. Release early,
then in the green band, then keep the button down. The wrist position at
contact changes with your timing. An early release opens the racket face
and risks going long. A late release closes it and risks the net. Compare
that last attempt with a kick serve using **J**. The higher arc and extra
topspin give you more room for error.

For returns, run first, then hold a shot to load your legs and turn.
An early read gives time for a full stroke. Starting late can leave a
short, high ball that invites the opponent inside the baseline.

## Track an overhead

Select **13 / 17** in the stroke viewer. Use **C** for the side view.
Press **N**, then tap **Shift + Left** five times. A quarter of a second
before contact, the free hand reaches up and the racket is still high.
Step forward. The racket drops as the hips open. The hitting shoulder
rises to meet the ball, and the trailing leg comes through in the air.
The feet land in reverse order and step back into the ready stance.

Press **F6** and select **From volley to smash**. Use **N** to stop at
shot eight, then use **G** and **T** to inspect the turn. The player starts
on the backhand side. Watch the hips reverse before the shoulders
as the player adjusts for the smash.

## Review a point you played

After the point, press **R**, then **T**. The replay pauses at the hit
nearest the playhead. Use **N** to move between shots. The stepping keys
also work here. Time zero is the recorded impact.

- The left card follows your position on the timeline. The two paths
  show the hand and the centre of the strings over the last 0.19 seconds.
- The right card stays on the impact. For returns, **Turn lead / goal**
  compares how long you held the shot with the time that player needs for
  a full swing. A turn lead of 120 ms against a goal of 300 ms means you
  could start around 180 ms earlier on the next similar feed. Keeping
  enough room to extend your arm still matters.
- A serve shows how early or late you released the button. Zero is the
  centre of the green zone. A negative time is early.
- Press **B** to inspect a bounce or **R** to pick up the match again.

### Sample feed

| Vale at contact | Swing path | Ball speed | Spin |
| --- | ---: | ---: | ---: |
| H drive | +12° | 111 km/h | 911 rpm |
| J topspin | +30° | 98 km/h | 3,112 rpm |

These are rounded readings from **Two Shots** on the hard court. A live
return can differ with the incoming ball, positioning and preparation.

## Reference material

### Slow-motion examples

- [Forehand](https://www.youtube.com/watch?v=DWUK250cQAE) shows the rear
  heel rising as the hips start to open.
- Watch the free arm on a [one-handed backhand](https://www.youtube.com/watch?v=RqosPKLtT-4).
  Compare how the chest comes through on a
  [two-handed backhand](https://www.youtube.com/watch?v=60WWCzZOf1k).
- [Serve](https://www.youtube.com/watch?v=aFwFklEQrf0) shows how the
  shoulders change height between the toss and contact.
- [Overhead preparation](https://www.youtube.com/watch?v=z6OU4nl92cw&t=196s)
  shows the free arm rising while the player turns under a lob.

### Other references

- [Cross, Lindsey and Andruczyk on tennis strings](https://www.physics.sydney.edu.au/~cross/PUBLICATIONS/14.%20StringTests.PDF#page=2)
  gives a reference duration for ball contact with the strings.

- [2K's TopSpin 2K25 showcase at 0:14](https://www.youtube.com/watch?v=UMnic09YqKQ&t=14s)
  provided a visual reference for racket lag, body rotation and the finish.
- [Forehand biomechanics](https://pmc.ncbi.nlm.nih.gov/articles/PMC3761830/)
  discusses how the racket path changes with the amount of topspin.
- [USTA stroke guide](https://s3.amazonaws.com/ustaassets/assets/1/15/12030_grips_preparation_serve_brochure_8-5x11_fyig.pdf#page=3)
  shows the non-hitting hand supporting the takeback.
- [Backhand biomechanics](https://pmc.ncbi.nlm.nih.gov/articles/PMC4306773/)
  discusses differences in how one- and two-handed players generate speed.
- [The phases of the serve](https://pmc.ncbi.nlm.nih.gov/articles/PMC3445225/)
  describes the timing of shoulder rotation and acceleration.
- [Serve positions across studies](https://www.frontiersin.org/journals/sports-and-active-living/articles/10.3389/fspor.2024.1432030/full)
  covers the trophy position, low point and impact.
- [Serve kinematics](https://pubmed.ncbi.nlm.nih.gov/21984513/)
  describes how the racket moves across three types of serve.

The game uses its own poses, timing curves, player designs and ball simulation.
