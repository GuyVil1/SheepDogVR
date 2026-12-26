# HD offline tools

These Python scripts are the private-workspace pipeline sources. Use a fresh directory outside Git with 00_Tools, 01_Originals, 02_Inventory, 05_Temp and 06_Pack_HD. Copy the six .py files into 00_Tools. Use Python 3.12+ on Windows and Pillow. Provide your own 01_Originals/manifest.json and matching source data, the Rewooled tools under 00_Tools/Rewooled/tools, and RealESRGAN under 00_Tools/RealESRGAN. The pipeline checks workspace layout and input identities. Do not copy the scripts over an approved workspace.

Run python -B 00_Tools/test_hd_pipeline.py before production. Run python -B 00_Tools/hd_pipeline.py --help for selection and dry-run options. The production scripts require the matching inventory, pilot and smoke records. Only the six pipeline tests were run for the migration. Full restoration was not repeated.

The Windows package retains its own [runtime implementation](../../PCVR/tools/standalone/upscale.py) and [notices](../../PCVR/tools/standalone/anime-notices/PROVENANCE.md). The Quest transfer checks the approved pack manifest separately.
