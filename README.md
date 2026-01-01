
# Fortune's Foundation
A clone of Fortune's Foundation from the Zachtronics Solitaire Collection. 
![Solitaire Game with four colored suits and 22 tarot cards](example.png "Fortune's Foundation")

## How to play
Try to deposit all the cards at the top of the screen.
Tarot cards can be deposited starting with 0 stacking toward 21, or 21 stacking toward 0- from either end.
Playing cards can be deposited from Ace, 2, 3, etc, to King.
Cards can be placed in empty stacks, or on cards of the same suit of +1/-1 rank.
A single card can be placed over the four playing card deposits, blocking them until it is removed.
Drag with Left click to move entire stacks at once. Drag with Right click to move single cards.
Press R to restart.

## How to build and run
Run `build.bat`, then run `main.exe`.
All you should need is a cl.exe compiler in your path. If you have Visual Studio installed, you can run `vcvarsall x64` to put cl.exe in your path.
If your version of MSVC doesn't support the address sanitizer, you can remove `/fsanitize=address` from build.bat.

## Note on winnability
This clone gives you a random board every time. However, the creator has stated that the original game is only solvable ~1% of the time, so the released version of Fortune's Foundation ships with 20k known solvable seeds. I have not done this!

