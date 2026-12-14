using System;
using System.Collections.Generic;
using UnityEngine;
using UnityEngine.Rendering;
using UnityEngine.Rendering.HighDefinition;

namespace BreakPoint
{
    internal sealed class CourtAudio
    {
        AudioSource sound;
        AudioClip strike, bounce, cheer;
        AudioClip Tone(float hz, float seconds, float decay, float noise)
        {
            var samples = new float[(int)(24000 * seconds)];
            var rng = new System.Random(12);
            float smooth = 0;
            for (int i = 0; i < samples.Length; i++)
            {
                float t = i / 24000f;
                smooth = .79f * smooth + .21f * ((float)rng.NextDouble() * 2 - 1);
                samples[i] = (noise * smooth + .43f * Mathf.Sin(6.283f * t * hz * (1 - .55f * t))) * Mathf.Exp(-t * decay) * Mathf.Min(1, t * 500);
            }

            var clip = AudioClip.Create("Court", samples.Length, 1, 24000, false);
            clip.SetData(samples, 0);
            return clip;
        }

        public CourtAudio(Transform view)
        {
            if (!view.GetComponent<AudioListener>())
                view.gameObject.AddComponent<AudioListener>();
            sound = view.gameObject.AddComponent<AudioSource>();
            strike = Tone(172, .21f, 27, 1.2f);
            bounce = Tone(97, .17f, 36, .38f);
            cheer = Tone(0, 1.5f, 2, 1);
        }

        public void AfterStep(Rally game, int hits, int b, Rally.Phase phase)
        {
            if (game.Hits > hits || phase == Rally.Phase.Toss && game.State == Rally.Phase.InPlay)
                sound.PlayOneShot(strike, .82f);
            if (game.Bounce > b && game.VY > .45f)
                sound.PlayOneShot(bounce, Mathf.Clamp(game.VY * .105f, .06f, .64f));
            if (phase != game.State && (game.Over || game.State == Rally.Phase.Point))
                sound.PlayOneShot(cheer, .6f);
        }
    }
}
