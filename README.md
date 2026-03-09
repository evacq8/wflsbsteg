# wflsbsteg: Wav File Least Significant Bit Steganography

This is a silly single file C program which is able to encode and read .wav files with a secret message by storing data using the **L**east **S**ignificant **B**it of each sample.
By doing this, audio remains practically indistinguishable to human ears. (maximum change of 0.001526% relative to the max amplitude for 2-byte samples)
I probably programmed this really inefficiently, I'm sorry in advance haha.

[An original, unchanged .wav file](assets/gehenna.wav)

[Same file encoded with the message "ATTACK AT DAWN."](assets/gehenna-encoded.wav)

*Song: Gehenna by Loathe*

It stores 1 bit per sample, and the first 32 samples (4 bytes) are dedicated to storing the message length so the program knows how much to read.

# Usage

*If you want to read a secret message:*
```bash
wflsbsteg encoded_file.wav
```
*If you want to encode a file with a secret message:*
```bash
wflsbsteg original_file.wav output_file.wav
# then you will be prompted to enter the message
```

# To-do

- [ ] Make it so you can hide entire files within .wav files instead of just text.
- [ ] Support .wav files which don't use 2-byte samples.
- [ ] Prevent program from prematurely clipping header if metadata contains the string "data".



