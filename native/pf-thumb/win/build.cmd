@rem task PF P7: build the Explorer thumbnail DLL and its test (run from a Visual Studio x64 developer prompt)
cl /nologo /O2 /EHsc /W3 /LD /DUNICODE /D_UNICODE pf_thumb.cpp /link /DEF:pf_thumb.def /OUT:pf-thumb.dll || exit /b 1
cl /nologo /O2 /EHsc /W3 /DUNICODE /D_UNICODE test_thumb.cpp /link /OUT:test_thumb.exe || exit /b 1
