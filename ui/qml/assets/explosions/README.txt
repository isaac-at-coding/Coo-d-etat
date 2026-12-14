Coo d’Etat | V2 shared explosion
Use this folder in place of the five separate V2 explosion sequences.
All 24 frames are unchanged copies of the largest V2 artwork with neutral filenames.
Read files from the top level of manifest.json. Share the image resources across all instances.
Select variants[key] per effect. Its ms array holds the display duration of each frame in milliseconds.
Use cumulative elapsed time, play once and remove at durationMs. Each instance has its own clock.
Keep the image centred at the impact point. Preserve transparent margins and use smooth scaling.
If the old V2 image item was S units square, set width and height to S * scaleFromMaster.
Alternatively, if specifying a desired Fowlitzer visible peak width W, set the shared master item size
to W * 256 / 200, then multiply by scaleFromMaster. Do not apply percent again.
Only change rendering. Keep the existing game mechanics unchanged.
