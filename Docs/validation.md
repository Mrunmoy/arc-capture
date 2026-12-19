# Desktop reconstruction trial

The Windows test used Qt 6.8.3 and COLMAP 4.2.1. The application imported the photos, processed them through the same Studio worker used by the GUI, then reopened the outputs in the Qt viewer. The first flowerpot run used CPU features and matching and GPU depth maps on an RTX 5070 Ti. Current builds try GPU matching when available.

## Public input

[Natowi’s flowerpot](https://github.com/natowi/dataset_flowerpot/tree/bfef9dc6642da5f5b3cc0fdae5816d4bfd5d59b5) contains 81 real turntable photos in mixed orientations. The printed reference is Samantha Porter’s [Scale for Small-Object Photogrammetry](https://hdl.handle.net/11299/172480). The dataset and the local adapted comparison images and example models are under [CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/). These data are separate from the MIT source code and are not bundled in the repository.

Select the extracted `full_dataset` folder in **Import folder**, then choose **Build mesh**. When the job finishes, compare **Points** and **Mesh**. Choose **Remove flat base**, then **Object** to inspect the separate tabletop result. Exact counts vary with hardware and matching settings.

| Measurement | Observed |
| --- | ---: |
| Registered photographs | 81 of 81 |
| Sparse points | 45,908 |
| Mean sparse reprojection error | 0.954375 px |
| Fused points | 866,762 |
| Full mesh vertices / triangles | 239,934 / 476,467 |
| Object mesh vertices / triangles | 662,302 / 1,315,941 |
| Boundary edges, full / object | 3,367 / 8,521 |

The comparison projected reconstructed vertices onto three undistorted input views (151052, 151148 and 151223). The rim, hollow interior and tapered sides are visible above the reference plane. Some grooves are softened, and the lip and interior contain artifacts. Both meshes have open edges. These are unscaled reconstructions for inspection. The same photos contributed to alignment, so the comparison checks consistency only. Dimensional accuracy and watertightness require separate validation.

## Controls and reliability

- The first 12 filenames in the [COLMAP South Building set](https://colmap.github.io/datasets.html) aligned on both CPU and GPU matching runs. The CPU run produced 1,850 sparse points and the GPU run produced 1,895. Both had about 0.65 px mean reprojection error.
- Three unrelated images failed to register. The trial exited with an error and preserved the input session.
- A separate Windows checkout in a path containing spaces built using cached archives plus newly downloaded Qt and MinGW packages.
- Source and visual reviews led to tests for early cancellation, preserving earlier results, partial gallery recovery, 32-bit PLY face counts and damaged geometry. See [development checks](quality.md).
