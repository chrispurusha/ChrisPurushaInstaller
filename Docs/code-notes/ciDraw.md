# ciDraw.c

## 1. The list
The text, buttons, list and scroll bar are SynthLib's `synthlibSimpleWindow`, shared with the applications' librarian. The
panel view is given `press` rather than `click`, which would repeat while the pointer is dragged.

## 2. A product's row
The application above, the plug-in below, or the only one in the middle. Buttons carry the model's row, not the product.

## 3. Tooltips
SynthLib's `tooltip.h`. A version says its words as it is drawn; what can be pressed is found from the window's hits at the
end of the frame. In the list only the part that shows counts. On or off is in the Help menu, and on Linux, which has no
menu, on a button; it is kept in the settings as `tooltips`.
