#include <stdio.h>
#include <stdint.h>
#include <string.h>

/* Wav files start with a HEADER chunk (usually 44 bytes but can vary)
 * The easiest way to navigate to the end of the HEADER chunk is to find the string "data"
 * Plus: ignore the next 4 bytes because the 'dataSize' settings is stored there.
 * KNOWN ISSUE: If metadata within the header also contains the string "data", the function will end prematurely.
 */
void find_and_copy_header(FILE *in, FILE *out) {
	// If the 4 matching bytes (ascii: d, a, t, a) are found in order, ladies and gentlemen, we gottem.
	char dataStr[4] = "data";
	int dataIdx = 0; // look for 'd'
	
	char ch; // current ascii character
	
	// Loop-copy data until dataStr is traversed or fread outputs 0 (error/end of file)
	// note: fread(&c, 1, 1, in) will move cursor forward as well as update the 'ch' variable.
	while (dataIdx < 4 && fread(&ch, 1, 1, in) == 1) {
		if(out != NULL) fwrite(&ch, 1, 1, out); // Write to output file
		// If this char is a match look for next letter
		if (ch == dataStr[dataIdx]) dataIdx++; 
		// ...Otherwise, reset search index BUT also check if this is the first char again
		else { 
			dataIdx = 0;
			if (ch == 'd') dataIdx = 1;
		}
	}

	// Now skip and copy the next 4 bytes (which hold the 'dataSize' info)
	for (int i=0; i < 4; i++) {
		if (fread(&ch, 1, 1, in) != 1) break; // quit if theres an error (e.g. previous while loop ended without finding "data")
		if(out != NULL) fwrite(&ch, 1, 1, out);
	}
	return;
}

void decode(char encoded_file_name[]) {
	FILE *file = fopen(encoded_file_name, "rb");
	if (file == NULL) {
		printf("Error opening input file: %s\n", encoded_file_name);
		return;
	}
	find_and_copy_header(file, NULL);

	// Read message length (first 32 samples)
	uint32_t msgLength = 0; // in bits/samples
	for (int i = 0; i < 32; i++) { 
		int16_t sample;
		fread(&sample, 2, 1, file);
		int bit = sample & 1; // Get LSB
		/* This line places bits in their respective positions
		 * (uint32_t)(bit << i) creates a uint32_t with the bit in the i-th place from the right.
		 * e.g. with uint8_t instead: (1 << 4) = 00010000
		 * Then, the '|=' is a bit-wise OR operator which compares the existing msgLength to our other uint32_t.
		 * e.g. with uint8_t instead: 00100100 | 10000000 = 10100100
		 */
		msgLength |= (uint32_t)(bit << i);
	}

	if (msgLength % 8 != 0) {
		printf("Message size did not cleanly divide into characters; Are you sure this file is encoded?\n");
		return;
	}
	int msgCharLength = msgLength / 8; // How many characters in msg?
	printf("The message is %u samples/bits big and %d characters long.\n", msgLength, msgCharLength);

	char secret_message[msgCharLength]; 
	
	// Now read actual data
	for (int charIdx = 0; charIdx < msgCharLength; charIdx++) {
		secret_message[charIdx] = 0;
		for (int bitIdx = 0; bitIdx < 8; bitIdx++) {
			int16_t sample;
			fread(&sample, 2, 1, file);
			int bit = sample & 1; // Get LSB
			secret_message[charIdx] |= (uint32_t)(bit << bitIdx);
		}
	}

	printf("%s", secret_message);
	fclose(file);
	return;
}

void encode(char input_file_name[], char output_file_name[]) {
	// Check if output file exists to warn user that they'll be overriding it.
	FILE *exist_check_file = fopen(output_file_name, "r");
	if (exist_check_file != NULL) {
		fclose(exist_check_file);
		printf("Uh, the output file %s already exists. Are you sure you want to override it? (y/n): ", output_file_name);
		char choice = getchar();
		// 'consume' all other possible characters from input stream up until the \n from pressing enter.
		while (getchar() != '\n'); // Calling getchar() consumes the next char in the input stream.
		if (choice != 'y') return;
	}

	FILE *infile = fopen(input_file_name, "rb"); // Open input file in binary read mode
	FILE *outfile = fopen(output_file_name, "wb"); // Open output file in binary write mode (+ create)
	if (infile == NULL) {
		printf("Error opening input file: %s\n", input_file_name);
		return;
	}
	find_and_copy_header(infile, outfile);

	 /* How encoding works:
	 * Uses the least signifigant bit of each sample to store a hidden message.
	 * The first 32 samples store a length header
	 */
	// Samples are usually stored in 2 byte samples (Little-endian)
	
	char secret_text[256];
	printf("Enter your secret message:\n");
	fgets(secret_text, sizeof(secret_text), stdin);

	uint32_t msgLength = strlen(secret_text) * 8; // amount of bits - and therefore samples - needed to store message
	// Write msgLength into the first 32 samples.
	for (int i = 0; i < 32; i++) {
		int16_t sample;
		fread(&sample, 2, 1, infile); // Read 2 bytes (size of one sample)

		uint16_t targetLSB = (msgLength >> i) & 1;

		/* This line swaps out the LSB by using bit-wise operators
		 * ~1 uses the NOT operator to flip every bit in the 2-byte number 1:
		 * NOT(00000000 00000001) = 11111111 11111110
		 * then the (&)AND operator compares each sample bit(#) to the bits in '~1'; effectively setting last bit to zero:
		 * ######## ######## AND 11111111 11111110 = ######## #######0
		 * then the (|)OR operator compares this with the targetLSB(?) in 2-byte form:
		 * ######## #######0 OR 00000000 0000000? = ######## #######?
		 */
		sample = (sample & ~1) | targetLSB;
		fwrite(&sample, 2, 1, outfile);
	}
	
	// Write secret text
	for (int charIdx = 0; charIdx < strlen(secret_text); charIdx++) {
		for (int bitIdx = 0; bitIdx < 8; bitIdx++) {
			int16_t sample;
			fread(&sample, 2, 1, infile);

			uint16_t targetLSB = (secret_text[charIdx] >> bitIdx) & 1;

			sample = (sample & ~1) | targetLSB;
			fwrite(&sample, 2, 1, outfile);
		}
	}

	// Then copy the rest of the audio as normal.
	uint16_t remainder;
	while (fread(&remainder, 2, 1, infile) == 1) {
		fwrite(&remainder, 2, 1, outfile);
	}

	printf("Changed LSB of the first %d samples (%d for data + 32 for storing length)\n", msgLength+32, msgLength);
	
	fclose(outfile);
	fclose(infile);
}

int main(int argc, char *argv[]) {
	if (argc > 1 && (strcmp(argv[1], "--help") == 0 || strcmp(argv[1], "-h") == 0)) {
		printf("Usage:\n(encoding file with secret) %s unsuspecting_file.wav encoded_output_file.wav\n(reading secret from file) %s encoded_file.wav\n", argv[0], argv[0]);
	}

	if (argc == 3) {
		printf("You passed 2 arguments, you will be encoding %s with your message and saving it to %s\n", argv[1], argv[2]);
		encode(argv[1], argv[2]);
	} else if (argc == 2) {
		printf("You passed 1 argument, you will be reading the message from %s\n", argv[1]);
		decode(argv[1]);
	} else {
		printf("Wrong amount of arguments passed.\n");
	}
	return 0;
}
