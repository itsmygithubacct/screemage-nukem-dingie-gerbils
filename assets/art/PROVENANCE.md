# Art provenance

Original prompts are recorded in [prompts.json](prompts.json).

| File | Generation | Post-processing |
| --- | --- | --- |
| `hero_wedge.png` | Built-in image generation | Pillow cropped to the visible alpha bounds with a safety margin, resized proportionally with Lanczos, and centered on a 512×512 RGBA canvas with transparent padding. Saved a fresh PNG without metadata. |
| `hero_mabel.png` | Built-in image generation | Pillow cropped to the visible alpha bounds with a safety margin, resized proportionally with Lanczos, and centered on a 512×512 RGBA canvas with transparent padding. Saved a fresh PNG without metadata. |
| `hero_doodle.png` | Built-in image generation | Pillow cropped to the visible alpha bounds with a safety margin, resized proportionally with Lanczos, and centered on a 512×512 RGBA canvas with transparent padding. Saved a fresh PNG without metadata. |
| `hero_crumbs.png` | Built-in image generation | Pillow cropped to the visible alpha bounds with a safety margin, resized proportionally with Lanczos, and centered on a 512×512 RGBA canvas with transparent padding. Saved a fresh PNG without metadata. |
| `title_bg.png` | Built-in image generation | Pillow center-cropped to 16:9, resized with Lanczos to 1600×900, and saved a fresh RGB PNG without metadata. |
| `boss_chad.png` | Built-in image generation with Wedge and Mabel as style references | Pillow cropped to the visible alpha bounds with a safety margin, resized proportionally with Lanczos, and centered on a 512×512 RGBA canvas with transparent padding. Saved a fresh PNG without metadata. |
| `boss_scratchmo.png` | Built-in image generation with Wedge and Mabel as style references | Pillow cropped to the visible alpha bounds with a safety margin, resized proportionally with Lanczos, and centered on a 512×512 RGBA canvas with transparent padding. Saved a fresh PNG without metadata. |
| `boss_vacuubot.png` | Built-in image generation with Wedge and Mabel as style references | Pillow cropped to the visible alpha bounds with a safety margin, resized proportionally with Lanczos, and centered on a 512×512 RGBA canvas with transparent padding. Saved a fresh PNG without metadata. |
| `boss_doomball.png` | Built-in image generation with Wedge and Mabel as style references | Pillow cropped to the visible alpha bounds with a safety margin, resized proportionally with Lanczos, and centered on a 512×512 RGBA canvas with transparent padding. Saved a fresh PNG without metadata. |
| `boss_fluffington.png` | Built-in image generation with Wedge and Mabel as style references | Pillow cropped to the visible alpha bounds with a safety margin, resized proportionally with Lanczos, and centered on a 512×512 RGBA canvas with transparent padding. Saved a fresh PNG without metadata. |
| `mentor_blorp.png` | Built-in image generation with Wedge and Mabel as style references | Pillow cropped to the visible alpha bounds with a safety margin, resized proportionally with Lanczos, and centered on a 512×512 RGBA canvas with transparent padding. Saved a fresh PNG without metadata. |
| `enemy_grunt.png` | Built-in image generation with Wedge and Mabel as style references | Pillow cropped to the visible alpha bounds with a safety margin, resized proportionally with Lanczos, and centered on a 512×512 RGBA canvas with transparent padding. Saved a fresh PNG without metadata. |
| `bg_stage1.png` | Built-in image generation with `title_bg.png` as references | Pillow center-cropped to the target aspect ratio, resized with Lanczos to 1920×768, and saved a fresh RGB PNG without metadata. |
| `bg_stage2.png` | Built-in image generation with `title_bg.png` as references | Pillow center-cropped to the target aspect ratio, resized with Lanczos to 1920×768, and saved a fresh RGB PNG without metadata. |
| `bg_stage3.png` | Built-in image generation with `title_bg.png` as references | Pillow center-cropped to the target aspect ratio, resized with Lanczos to 1920×768, and saved a fresh RGB PNG without metadata. |
| `bg_stage4.png` | Built-in image generation with `title_bg.png`, `boss_doomball.png` as references | Pillow center-cropped to the target aspect ratio, resized with Lanczos to 1920×768, and saved a fresh RGB PNG without metadata. |
| `intro_1.png` | Built-in image generation with `title_bg.png` as references | Pillow center-cropped to the target aspect ratio, resized with Lanczos to 1600×900, and saved a fresh RGB PNG without metadata. |
| `intro_2.png` | Built-in image generation with `title_bg.png` as references | Pillow center-cropped to the target aspect ratio, resized with Lanczos to 1600×900, and saved a fresh RGB PNG without metadata. |
| `intro_3.png` | Built-in image generation with `hero_wedge.png`, `hero_mabel.png`, `hero_doodle.png`, `hero_crumbs.png` as references | Pillow center-cropped to the target aspect ratio, resized with Lanczos to 1600×900, and saved a fresh RGB PNG without metadata. |
| `intro_4.png` | Built-in image generation with `hero_wedge.png`, `hero_mabel.png`, `hero_doodle.png`, `hero_crumbs.png`, `mentor_blorp.png` as references | Pillow center-cropped to the target aspect ratio, resized with Lanczos to 1600×900, and saved a fresh RGB PNG without metadata. Later re-encoded losslessly with Pillow (zlib level 7); the pixels are unchanged. |
| `ending.png` | Built-in image generation with `hero_wedge.png`, `hero_mabel.png`, `hero_doodle.png`, `hero_crumbs.png`, `boss_doomball.png` as references | Pillow center-cropped to the target aspect ratio, resized with Lanczos to 1600×900, and saved a fresh RGB PNG without metadata. |

**License note** — Original work made for this project.

## Combat sprites

The built-in image generation tool produced the original transparent full-body pose sheets,
hero special sequences, boss attacks, projectiles and pickups. The exact prompts for the
shipped sheets are in `sprites/prompts.json`. The Fuzz Grunt was redrawn to give him a
readable ferret muzzle and tail.

Packing isolates the alpha silhouettes, retains detached props, trims transparent margins
and resamples the art with a Lanczos filter. The 640 × 640 atlases each contain sixteen
160 × 160 cells in reading order. Actor art uses a planted-foot anchor at (80, 144) and a
96-pixel standing reference height. The renderer scales that height to the simulation's
standing hurtbox and reflects the frame and its pivot together for left-facing actors.
Effect cells fit the game object's destination rectangle. The frame grid and anchor live
in `include/sg_sprites.h`, with state sequences in `sprites/animations.def` and attack timing resolved in `src/sprites.c`.
