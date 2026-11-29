# Qishui synthetic fixtures

- `sample-encrypted.mp4`: 1 s AAC sine wave encrypted with ffmpeg CENC
  (`cenc-aes-ctr`), key `00112233445566778899aabbccddeeff`.
- `sample-expected.mp4`: reference plaintext produced by
  `520Qiuyu/qishui-decrypt-tool` `lib/cenc.js`.
- `sample.playauth`: synthetic PlayAuth generated from the same key; verified
  against the upstream `decodeSpadePure` implementation.

No commercial music or real PlayAuth is included. Regenerate with
`tests/make_qishui_sample.py` (requires ffmpeg; Node optional for expected).
