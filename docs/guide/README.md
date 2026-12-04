# Four-Channel PDM MEMS Microphone: Build Guide

This folder is a complete Overleaf project for the beginner guide. Part I documents the verified one-channel MP34DT01-M acquisition stage (DFSDM and circular DMA). Part II extends it to four synchronized microphones streamed to a PC as a USB Audio Class microphone and recorded in Audacity. Part III covers the SolidWorks design, 3D printing and assembly of the spherical housing, stand and enclosure.

## Open in Overleaf

1. Sign in at <https://www.overleaf.com/>.
2. Select **New Project** and then **Upload Project**.
3. Upload `Four_Channel_MEMS_Microphone_Guide.zip`.
4. Open **Menu** in the Overleaf editor.
5. Set **Main document** to `main.tex` if Overleaf does not select it automatically.
6. Set **Compiler** to **pdfLaTeX**.
7. Select **Recompile**.

## Files required by the project

- `main.tex` - the complete guide and formatting.
- `media/image1.png` - PDM signal-path diagram.
- `media/image2.png` - circular-DMA diagram.
- `media/image3.png` - breadboard wiring diagram.
- `media/image4.png` - CubeMX pin-selection diagram.
- `media/image6.png` - four-channel signal-path diagram.
- `media/audacity_4ch.png` - four-channel Audacity recording.
- `media/wiring_4mics.jpg` - photo of the working four-microphone circuit.
- `media/prototype_open.jpg` - photo of the circuit on the printed plate with the open sphere.
- `media/assembly_front.jpg`, `media/printed_parts_top.jpg` - photos of the printed prototype.
- `media/cad_sphere.png`, `media/cad_stand.png`, `media/cad_box.png`, `media/cad_housing_section.png` - SolidWorks renders.
- `media/tetra_geometry.png`, `media/housing_drawing.png`, `media/base_drawing.png` - dimensioned design drawings.
- `media/image5.png` - verified STM32CubeIDE Live Expressions screenshot. The LaTeX source crops this image so only the five successful variables are shown.

Do not rename or remove the `media` folder unless the corresponding paths in `main.tex` are also changed.

## Scope

The guide ends at a verified four-channel USB recording. Calibration and acoustic testing are the next stage.
