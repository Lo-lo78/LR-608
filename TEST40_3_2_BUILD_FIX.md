# TEST40.3.2 — JUCE Label compile fix

Base: TEST40.3.1. GitHub Actions run 130771061705 failed in MouseUI.cpp at lines 167 and 169 (MSVC C3668 and C2039). The callback `editorHidden(TextEditor*)` is not a virtual member of `juce::Label`. Replace the override and its qualified base call with `editorAboutToBeHidden(TextEditor*)`, the protected virtual hook documented by JUCE. Keep the existing asynchronous SafePointer callback so that focus restoration runs after the temporary editor closes. No other runtime code changed. The previous preset tree pointer fix remains intact.

Updated the source-level integration guard to use the proper JUCE API and verify the deferred callback. All five Python source-level checks passed. Full Windows compilation and interactive NVDA/mouse testing remain to be verified on GitHub Actions/REAPER.
