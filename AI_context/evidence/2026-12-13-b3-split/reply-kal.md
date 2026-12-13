Thanks, split as you asked:

- This PR now keeps the SANA-II reads alive under a shortage, with `tapsink` and its own part of the Readme (the receive path in the link layer section).
- Bounding and draining the reassembly queues is #2731, with its own part of the Readme.

Each takes its own bump, to 5.60 on top of #2714; whichever of the two is merged second moves to 5.61. Both are on current master, measured again there each on its own; the results are in the descriptions.
