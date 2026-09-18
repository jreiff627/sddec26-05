TO USE USB REGRESSION TEST:
1. Install an actual bash terminal from https://www.msys2.org/
2. Run ```pacman -Syu``` it will ask you to restart the terminal during the process. When you do run the command again
3. Run ```pacman -Sy``` to sync the new stuff
4. Run ```pacman -Syu``` one more time to verify everything is up to date
5. ensure you have ```MSYS2 MINGW64``` terminal open. There are multiple terminals that are installed with the msys2 install
6. Run ```pacman -S mingw-w64-x86_64-gcc mingw-w64-x86_64-libserialport```
7. cd into the ```RegressionScripts``` folder
8. Run ```gcc -o USBRegressionTest.exe USBRegressionTest.c -lserialport -lsetupapi```
9. Run ```./USBRegressionTest``` to run the test script with the FC connnected to your device. There will be log outputs. 