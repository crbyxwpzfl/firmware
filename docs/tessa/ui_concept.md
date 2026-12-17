# TESSA UI concept (raw spec by the owner)

Sketches: [concept_fotos/](concept_fotos/). Interpreted and refined in [ui_plan.md](ui_plan.md); the plan wins where they differ.

## ui concpet
- main message container that lists message bubbles of one channel.
- each message inside the main message container is displayed as a bubble sender: bold, message: normal text.
- text input filed below main message container spanning almoste the full width
- info bubble next to the text input field filling the remaining width (same hight as text input field) this should display the battery percentage and if there is an gps fix and what channel is currently active
- arrow keys up down move the selection between main message container and text input field
- current selection is indicated by bold boarder around the container
- while main message container is selected: arrow keys left right cycle through channels and scroll wheel scrolls through messages
- while text input field is selected: see #basic input method and #T9 input method
- the button2 (send button) is used to send a message or jump to the text input field when jumping to the text input field a list of the canned messages instead of the predictive word overlay is shown.

## basic input method
- scroll wheel cycles through letters that show up as a vertical list overlay.
- scrollwheel press selects a letter and opens next letter selection overlay.
- space is also a selectable option in the letter selection overlay.

## T9 input method (while text input field is selcted)
- the button matrix 3x3 is used for T9 like free text
- each of the 9 keys has a few letters and number assigned to it, similar to a traditional T9 keypad
- pressing a key typs its number into the text box and a selection of the predictive words appears above it.
- the selection overlay draws a border around the currently typed input and the predicive words.
- the scroll wheel cycles through the predictive word suggestions.
- pressing the scroll wheel selects the currently highlighted predictive word.
- when a predictive word is selected, it replaces the currently typed input in the text box and adds a space after it.
- default is the typed numbers selected. so only pressing 1 and then scroll wheel will input 1 and a space after it into the text box.
- there is one key the 8 that also has 0 asigned but no letters (because 3x3 matrix) here pressing 8 is the default and 0 should always what ever number was typed befor plus 0 should be the frist predictive suggestion. if no number was typed before it shoud intput 8 into the text field and sugest 0 as the first predictive word. eg. a subsequent press now of the 8 key also inputs 8 into the text field so it now says 88 and suggest 00, 08, and 80 as the first predictive words. (this perhas can be optimiesed and changed here im not eniterly sure what the best behaviour should be)
- a press of button 2 (send button) while in the text input field sends the currently typed message to the current channel.
- when pressing send button outside of the text input field it jumps to the text input field and shows the list of canned messages. a selction puts the chosen canned message into the text input field and a second press of the send button sends it.
- deletion of single chars is not supported. only whole words can be deleted at once by choosing a special predictive word that is always present where it says 'del'. also there is 'exit' as constant member in the perdivitve text suggestions which when selected exits the text input mode. when one word is deleted the predictive suggestion overlay of the previous word opens again. this way the whole text input field can be cleared.


## nice to havse
- t9 input method
- fast very responsive eink display (optimiesed buffers)
- grayscale for secondary ui elements
- special chars eg ?, !, @, #, $, %, &, *, etc. by pressing the selction key (rotary encoder) while in the text input field wihtout any typed letters before instead of showing predictive word shows the special characters in selcetion overlay.
- fullscreen logo at boot
