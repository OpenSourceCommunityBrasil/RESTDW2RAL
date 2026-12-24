# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## What this is

**RESTDW2RAL** lets a REST Dataware project move to PascalRAL without rewriting its code. It reimplements RDW's *ServerEvents/ClientEvents* programming model on top of RAL, with **no RDW unit linked in**: property names, collection shapes, handler signatures and the `As*` accessors are copied from RDW deliberately, so the body of an existing handler compiles and behaves the same. `src/RALRESTDWCompat.pas` closes the last gap by aliasing the RDW type names (and re-declaring the enum *values*, since Pascal has no transitive exports).

Both halves matter equally: the server side (`TRALRESTDWModule` + `TRALRESTDWServerEvents`) and the client side (`TRALRESTDWClientEvents`). A change that only serves one of them is half a change.

It ships **three packages per compiler**, split so that nobody carries what they do not use. `RALRESTDW` is the events half plus the client transport, the DataModule, the massive types and the server context, and depends on PascalRAL plus the two packages that took over what it uses from the old core, `RALPluginAuthPackage` and `RALStoragePackage` (and `designide` on Delphi, for `RALRESTDWReg` - in 1.x it came through `PascalRALDsgn`, which is design-only in 2.0); `RALRESTDWDB` adds `TRALRESTDWClientSQL`, `TRALRESTDWDatabase` and `TRALRESTDWPoolerDB`, and needs `RALDBPackage` and a RAL database driver package (`RALDBFireDACPackage` on Delphi, `raldbsqldbpackage` on Lazarus; `RALDBFireDACLink`/`raldbsqldblink` in RAL 1.x); `RALRESTDWIndy` adds the server transport and needs `IndyRAL` and `RALModuleWebPackage` (the pooler serves `RootPath` through `TRALWebModule`). **This branch (`2.0`) follows RAL 2.0; `dev` stays on RAL 1.x.** A new unit goes in four places **of the package it belongs to**: the `.dpk`, the `.dproj` `<DCCReference>` list, the `.lpk`, and the Lazarus-generated `.pas`.

There is also `ferramentas/conversor`: `uConversor.pas` holds every rule and **three shells** stand over it - `rdw2ral.dpr` (console), `gui/rdw2ralgui.dpr` (Delphi window) and `gui-lazarus/rdw2ralgui.lpi` (Lazarus window). **Change the rule in the unit, never in a shell**, or they drift apart. A window is the path a migrating user is meant to take; the console is for scripting. The engine compiles on both compilers, which is why it carries no `System.IOUtils` and no generics: the file helpers at the top of the implementation are the replacement, and `PacotesDoIDE` is the one place that differs - the Delphi registry on one side, Lazarus's `staticpackages.inc` on the other, answering the same question about which engine packages the user has installed.

### The shells are the load-bearing idea

A converter can rewrite a `.dfm`. It cannot rewrite *code* with any confidence, and RDW's transports are driven from code constantly - across the official RDW demos `AuthenticationOptions.OptionParams` appears 40 times, `Active` 26, `RootPath` 9, `ServerMethodClass` 5. So this project carries a class wearing each RDW transport's face with RAL inside it, and **the converter only swaps the class name**:

| RDW | shell here | unit |
| --- | --- | --- |
| `TRESTDW*ServicePooler` | `TRALRESTDWIndyServicePooler` | `RALRESTDWIndyPooler` |
| `TRESTDW*ClientPooler`, `*ClientREST` | `TRALRESTDWClient` | `RALRESTDWClient` |
| `TServerMethodDataModule` | `TRALRESTDWDataModule` | `RALRESTDWDataModule` |
| `TRESTDWIdDatabase` | `TRALRESTDWDatabase` | `RALRESTDWDatabase` |
| `TRESTDWPoolerDB`, `TRESTDWFireDACDriver` | `TRALRESTDWPoolerDB`, `TRALRESTDWFireDACDriver` | `RALRESTDWPoolerDB` |
| `TRESTDWMassiveCache` + os tipos do massive | `TRALRESTDWMassiveCache` | `RALRESTDWMassive` |
| `TRESTDWServerContext` | `TRALRESTDWServerContext` | `RALRESTDWServerContext` |
| as classes de opção (auth, cripto, proxy, conexão) | `TRALRESTDW*` | `RALRESTDWOptions` |

Three rules follow from that, and breaking any of them breaks a migrated project:

1. **Publish everything the RDW class published, even what RAL cannot honour.** DFM streaming stops at the first unknown property and takes the whole form with it. An inert member says so in a comment beside itself; Delphi 12 rejects `deprecated` on a property, so the comment plus the converter's report is the whole warning channel.
2. **The mapping lives in `RALRESTDWOptions.pas`, never in a shell.** `TRALServer` is abstract and the engine is the descendant, so there is one shell per RAL *engine* (the migrating user picks it, the RDW class name does not decide). Keeping `RALRESTDWApply*` outside them is what makes the next engine a thin file instead of a second copy of the rules.
3. **Not every RAL base has a virtual constructor.** `TRALDBConnection.Create` is declared `overload`, not `override`, so it hides `TComponent`'s virtual one: a constructor declared in a descendant is never called when the form streams the component. `TRALRESTDWDatabase` initialises in `AfterConstruction`, which is virtual and runs before the first property is read. Check the ancestor before writing a constructor.
4. **A `var` string parameter is `String`, never `StringRAL`.** `StringRAL` is `UTF8String` - one byte per character against two. The compiler refuses the mismatch on a normal call, and on a handler bound through the DFM (matched by name, signature unchecked) it does not even refuse: it corrupts. `SendEvent(..., var AError)`, `OnAuthRequest` and `OnReplyEventStr`'s `Result` all take `String`, exactly as RDW declares them.

It is an IDE component package, not an application: no `main`, **no test suite and no CI** (`.github/` holds only `FUNDING.yml`). Fifteen units in `src/`, demos under `exemplo/`.

**Reference checkouts, all sibling directories, all read-only — never edit them:**
- `../PascalRAL-dev` — the RAL we build against: **2.0** (branch `dev`). RAL 1.x no longer compiles; the last commit for it is `3ac2d14`. Has its own `CLAUDE.md`; read it for `StringRAL`/`IntegerRAL`, `{$IFDEF FPC}@{$ENDIF}` on method pointers, `FixRoute`, `TRALParams`, typed params, `TRALModuleRoutes`, and the compiler recipes.
- `../RDW_Phoenix` — REST Dataware 2.1 (`OpenSourceCommunityBrasil/REST-DataWare`). The authority on what a member should be called and do. `CORE/Source/Basic/uRESTDW{Params,ServerEvents}.pas` and `CORE/Source/Consts/uRESTDWConsts.pas` carry almost all of it.
- `../RDW` — an older RDW checkout. Its `CORE/demos/Delphi/VCL` is where the real demos used to test the converter come from, and it is the authority on the 1.4.3 handler shape.

## Build / verify

There is nothing to run as a test. Verification is: compile the package, compile the demos, then run the demos against each other.

Install order — `RALRESTDW` requires `designide`, `PascalRAL`, `RALPluginAuthPackage` and `RALStoragePackage`:

```powershell
$bds = "C:\Program Files (x86)\Embarcadero\Studio\23.0"
$pub = "C:\Users\Public\Documents\Embarcadero\Studio\23.0"   # where Bpl and Dcp live
$dlp = "$bds\lib\Win32\release;$pub\Dcp"

# one per package, with the runtime list its .dpk actually requires
msbuild pkg\delphi\RALRESTDW.dproj     /t:Build /p:Config=Release /p:Platform=Win32 `
  /p:DelphiLibraryPath="$dlp" /p:UsePackages=true /p:DCC_UsePackage="rtl;designide;PascalRAL;RALPluginAuthPackage;RALStoragePackage"
msbuild pkg\delphi\RALRESTDWDB.dproj   ... /p:DCC_UsePackage="rtl;RALRESTDW;RALDBPackage;RALDBFireDACPackage"
msbuild pkg\delphi\RALRESTDWIndy.dproj ... /p:DCC_UsePackage="rtl;RALRESTDW;IndyRAL;RALModuleWebPackage"

# on Lazarus, installing means rebuilding the IDE, and only the design package installs
lazbuild --add-package --build-ide= pkg\lazarus\RALRESTDWDsgn.lpk
```

Four things about that command line, each of which has already cost an afternoon:

- **`/p:DelphiLibraryPath` is not optional on a workstation with many components installed.** Plain `msbuild` dies with `MSB6003` / "dcc could not be run": the targets fold the IDE's whole library path into `-U`, `-R`, `-I` **and** `-O`. `../PascalRAL/CLAUDE.md` has the long version. `%BDSLIB%` is empty outside `rsvars.bat`, so spell the path out.
- **`/p:UsePackages=true` with the right `/p:DCC_UsePackage`, or the `.bpl` comes out statically linked** and the IDE refuses it with a duplicate-unit error. Healthy sizes here: `RALRESTDW` 208 KB, `RALRESTDWDB` 92, `RALRESTDWIndy` 36 (on RAL 2.0, Delphi 13 Win32 optimized: 198, 91, 37).
- **The `.dproj` lists are not to be trusted** — `RALRESTDWIndy.dproj` named `RALDBFireDACLink` (copied from the database package) where the `.dpk` requires `IndyRAL`. That is fixed, but check the `.dpk`'s `requires` against the `.dproj` whenever the IDE rewrites one.
- **Building is installing**: the `.bpl` goes to `$pub\Bpl` and the `.dcp` to `$pub\Dcp`, which is where the registry already points. The IDE has to be closed, or the `.bpl` is in use.

What the IDE compiles when somebody builds a **demo** is not the `.bpl`: `ral_restdw\src` is on the library path, so it compiles the units from source. A stale `.dcu` left in `src/` hides the fix you just made — delete them (`*.dcu` is git-ignored, and the package writes its own to `pkg/delphi/Win32/Release`).

### Checking a source change without installing anything

The units compile straight against the sibling PascalRAL checkout, which is the fast loop (verified on Delphi 12, Athens 23.0). Write a throwaway `chk.dpr` outside the repo whose `uses` names the eight runtime units, and give `dcc32` the source paths — Windows-form paths, since Git Bash mangles a `/c/...` argument into something the compiler rejects:

```powershell
$bds = "C:\Program Files (x86)\Embarcadero\Studio\23.0"
$ral = "<repo>\..\PascalRAL\src"
$u = "$bds\lib\win32\release;$ral\base;$ral\base\plugins;$ral\base\modules;$ral\utils;$ral\database;<repo>\src"
$i = "$ral\base;$ral\languages;$ral\utils;<repo>\src"
& "$bds\bin\dcc32.exe" --no-config -B -Q `
  -NS"System;System.Win;Winapi;Vcl;Data;Data.Win;Xml;Web;Soap;Datasnap;FireDAC" `
  -U"$u" -I"$i" -N0"<out>" -E"<out>" chk.dpr
```

`RALRESTDWReg.pas` needs the design-time packages on top of that — a second `chk2.dpr` using only it, plus `-LU"rtl;designide"` (`designide.dcp` is in `$bds\lib\win32\release`, already on the `-U` path; there is no `DesignIntf.dcu` to find). The demos add one engine path each (`$ral\engine\indy`, `$ral\engine\netHTTP`) and need a generated `.res` — `brcc32 -fo<name>.res` over a one-line `.rc` written **without a BOM** (`Set-Content -Encoding ascii`; brcc32 rejects a UTF-8 BOM with "Bad character in source input").

**Filter dcc32's output for `(Error|Fatal): [EF]\d`, not for `\) (Error|Fatal):`.** A
missing resource comes out as `Error: E1026 File not found: 'X.res'` with no file name and
no parenthesis before it, so the narrower pattern reported a failed build as a success and
the absent `.exe` was only noticed later.

Expected noise, all pre-existing: `W1057` implicit string casts by the hundred (PascalRAL's own), one `W1055` on `TRALRESTDWParams` for the `published` block on a plain `TObject`. Anything else is yours.

**Compiling against the sources is not the whole check.** The `../PascalRAL` tree moves daily and the `PascalRAL.bpl` a user has installed can be weeks behind, so a brand-new RAL function compiles here and then refuses to install on their machine. That already happened once: `RALTools.RALSameName` landed 2026-09-10 and the installed package was from 2026-09-01. Build the package itself against the **installed** `.dcp` as well, which is the shape an install actually takes:

```powershell
$pub = "C:\Users\Public\Documents\Embarcadero\Studio\23.0"   # onde ficam Bpl e Dcp
& "$bds\bin\dcc32.exe" --no-config -B -Q -NS"..." `
  -U"$bds\lib\win32\release;$pub\Dcp;<repo>\src" -I"<repo>\src" `
  -LU"rtl;designide;PascalRAL;RALPluginAuthPackage;RALStoragePackage" -N0"<out>\dcu" -LE"<out>" -LN"<out>" RALRESTDW.dpk
```

That is how `MaxRedirects` was caught: `TRALClient` only grew it recently, so the shell's
`RedirectMaximum` compiled fine against the sources and then refused to install. It is
inert now, on purpose. `RALRESTDWIndy` builds the same way but needs the freshly produced
`RALRESTDW.dcp` on the `-U` path (add the `-LE` output directory), since the installed one
is older than the units it depends on.

It needs `pkg/delphi/RALRESTDW.res`, which the IDE generates and the repo does not track - `brcc32` over a one-line `.rc` produces a usable one. Prefer the oldest API that does the job: this package should install on a PascalRAL that is a few weeks old.

**Compile with range checking on at least once.** `dcc32 --no-config` leaves `$R` off, the IDE turns it on for every Debug build, and the difference is not academic: `TRALStringStream` ends every write in `WriteBytes`, which does `Write(ABytes[0], Length(ABytes))` - indexing `[0]` of an empty array. Harmless with the check off, `ERangeError` with it on, and it fires on something as ordinary as a param declared with no `DefaultValue`. Add `'-$R+'` to the dcc32 line (quoted, or PowerShell eats `$R` as a variable) and run the demos again.

**An empty param must not reach RAL at all** - not empty, and not created-and-left-blank. Both shapes break, in different builds:

| what you hand RAL | what happens |
| --- | --- |
| `AsString := ''` or a zero-length stream | `TRALStringStream` ends every write in `Write(ABytes[0], 0)` and every read in `Read(vBytes[0], 0)` - `ERangeError` under `$R+`, silent otherwise |
| a `TRALParam` with `Content = nil` | the multipart encoder does `vItem.AsStream.Position := 0` over `nil` - access violation in **every** build, as soon as a second body param makes the body multipart |

So `TRALRESTDWParams.AppendTo` skips the param entirely when `Size = 0`, which is also what RAL itself does (`TRALParams.AddParam(name, '')` returns `nil` and creates nothing). Nothing is lost: the declared param still exists on the other side and reads back as null, which is what "no value" means in RDW. `StoreText`/`StoreStream` keep building an empty stream - that is our own container, not RAL's.

### Lazarus

`lazbuild` builds the packages straight from the checkout, and Lazarus 3 with FPC 3.2.2 is installed here:

```powershell
C:\lazarus\lazbuild.exe --build-all pkg\lazarus\RALRESTDW.lpk
C:\lazarus\lazbuild.exe --build-all pkg\lazarus\RALRESTDWIndy.lpk
C:\lazarus\lazbuild.exe --build-all pkg\lazarus\RALRESTDWDB.lpk
C:\lazarus\lazbuild.exe --build-all exemplo\lazarus\cliente\cli_rdw2ral.lpi
```

`pascalral` and `pascalraldsgn` are already installed in that IDE, so the packages resolve. Two things to know:

- **The demo needs a `.res` that the repo does not track**, and `windres` here dies with `gcc: cannot exec 'cpp'`. Delphi's `brcc32` produces a plain Win32 `.res` that FPC reads fine - same one-line `.rc` recipe as above. Opening the `.lpi` in the IDE also generates it.
- **`lazbuild` writes `packagefiles.xml` into the working directory** and leaves `.obj` next to the demo. Both are in `.gitignore`; check `git status` before committing anyway.

Three FPC-only defects have already been caught this way, and all three compile silently on Delphi:

1. **`ftExtended` and `ftSingle` do not exist in FPC's `DB`.** Not a different value - the identifier is absent, so the whole `case` line has to go under `{$IFNDEF FPC}`.
2. **A method pointer needs `()` to be called.** `Result := FOnContar;` is the pointer in ObjFPC and the call in Delphi. Always write `FOnContar()`.
3. **Calling an overload of the enclosing routine by its bare name fails** with *Illegal expression*: `ApplyUpdates;` inside `function ApplyUpdates(var AError): Boolean`. `Self.ApplyUpdates()` resolves it on both compilers.

### End-to-end

`exemplo/delphi/servidor` + `exemplo/delphi/cliente` exercise every feature. For an automated pass, a console harness that drives `TRALRESTDWClientEvents` against the running server covers discovery, typed params, datasets, per-event auth and the failure paths in one run — that is how the current behaviour was validated (19 checks, all green).

**Our own demos are not the real check.** They were written against this code and agree with it by construction; a migrating user's project was not. `ferramentas/conversor/demos/` carries four real RDW demos **unconverted**, exactly as RDW publishes them minus credentials and machine paths - copy one out, convert it, compile it, and run it. Its `LEIAME.md` says what each exercises and what was blanked. `SimpleServer` is the smallest complete one and the fastest signal: set `Active = True` in its `.dfm` and drive `/teste` with every verb (the handler answers 200 for GET/DELETE and 201 for POST/PUT/PATCH, so a wrong status is a real failure and not a guess). That loop is what found every defect worth finding here - the wrong bind port, the duplicated `uses`, the missing `TRESTDWAuthBasic` alias, the `var String` mismatch.

Those demos come in two shapes and both must pass: `SimpleServer` is RDW 1.4.3 (`var Result: String`, `Routes = [crAll]`) and `FileTransfer` is RDW 2.1 (`const Result: TStringList`, `Routes.All`). Both work against the same installed package - see *Two handler shapes* below. The converter reports each rename it makes.

**Check the converted `.dfm` by RTTI, not by opening the IDE.** A property the shells do not
publish is invisible until the designer refuses the form, and finding them one dialog at a
time is a whole afternoon. A throwaway console program that links the eight runtime units,
calls `RegisterClasses` with the shell classes by hand and then walks a `.dfm` - resolving
each `object` line with `GetClass` and each `Prop.Sub = ` line with `GetPropInfo` - reports
the whole list in one run, including inside `Events = <item ...>` collections. Two things
are not published properties and must be skipped or they read as false positives: `Left`
and `Top` (from `TComponent.DefineProperties`) and `.Strings` (from `TStrings`). That probe
is how `CriptOptions`, `FailOverConnections`, `SSLVersions`, `SSLMode`, `ProxyOptions.Port`,
`MaxAuthRetries`, `RequestCharset`, `AccessControlAllowOrigin`, `VerifyCert`, `CertMode`,
`PortCert`, `OnWork*` and `BinaryCompatibleMode` were all found in one afternoon instead of
thirteen round trips through the IDE. `RegisterComponents` does nothing outside the IDE and
`LoadPackage` does not call a package's `Register`, so link the units - do not load the BPLs.

## Architecture

### Server authentication fails closed

`RALRESTDWApplyServerAuth` builds a `TRALServerBasicAuth` for `rdwAOBasic`. For `rdwAOBearer`, `rdwAOToken` and `rdwOAuth` only the application can say how a token is validated, so until an authenticator of its own is linked the shell puts `TRALRESTDWAuthRecusa` in `Authentication`: every route that is not skipped answers 500 with the reason. It used to leave `Authentication` nil, which is an open server. It is applied again when the pooler is activated, and never at design time. An authenticator the user linked is never replaced. A new engine shell must call it in the same two places.

### Server: the module discovers the events

`TRALRESTDWModule` (`src/RALRESTDWModule.pas`) is a `TRALModuleRoutes` attached to a `TRALServer`. It owns two route collections:

- `FRDWRoutes`, built in the constructor: `getevents` and `getservereventslist` (POST + OPTIONS), the two endpoints the client uses to mirror the server.
- the inherited `Routes`, one per RDW event.

**`AutoRoutes` (default `True`) is the feature that removes the manual step.** `AutoBuildRoutes` runs from `Loaded` and from `SetServer`, instantiates `ClassModule` once, walks its `TRALRESTDWServerEvents` components and calls `AddEventRoute` per event — which maps `Routes.AllowedMethods`/`SkipAuthMethods`, `CallbackEvent` and the IN params onto the `TRALRoute`. Hand-made or imported routes win: `AutoBuildRoutes` bails out when `Routes.Count > 0`, so it never overwrites what a developer wrote. `RefreshRoutes` is the public rebuild, also exposed as the *Refresh Routes* component-editor verb.

Every route in `Routes` ends in `ReplyRoutes`. `BindRoutes` wires them from `Loaded` and at creation time, so the request path does not write to shared route objects; `CanAnswerRoute` only fills in a route added by code afterwards.

`ReplyRoutes`, `GetEvents` and `GetServerEventsList` share a shape:

1. `AResponse.Answer(HTTP_Forbidden)` up front. Everything below only *replaces* it, so **a 403 from this module means "class not registered" or "AccessTag did not match", not an auth failure.**
2. `CreateModuleObject` → `vClass.Create(nil)` — a fresh data module per request, freed in a `finally`, so handlers are stateless. Owner is deliberately `nil`: the module's component list is shared across request threads and `TComponent.InsertComponent`/`RemoveComponent` have no lock. The handler reaches the module through `TRALRESTDWParams.Module`.
3. `DoCreate` fires the component's `OnCreate` once per instance — the per-request hook RDW users expect.
4. `TRALRESTDWServerEvents.ExecuteEvent` resolves the event (by route, then `DefaultEvent`) and runs `ReplyEvent` with the component's `IgnoreInvalidParams`.

**`servereventname` is a hint, not a filter.** `ReplyRoutes` reads it by name; when absent it tries the body (see the lone-param trap below) and only keeps the value if it matches a component. Otherwise it dispatches by route across every component — which is what makes the events callable from `curl`, JavaScript or any non-Delphi client with no knowledge of RDW conventions.

### Client: the mirror fills itself

`TRALRESTDWClientEvents` (`src/RALRESTDWClientEvents.pas`) keeps a local copy of the event definitions and needs a `TRALClient` in `RALClient`. `GetEvents` is a published **Boolean** property (RDW parity — setting it True fetches); the stream-returning method is `FetchEventsStream`, and `FetchEvents` does fetch-and-apply.

**`AutoFetch` (default `True`)** makes `FindEvent` pull the definitions the first time an unknown event is asked for, so a working client needs no design-time step either. `FFetched` is set *before* the network call so a failure cannot turn into one attempt per call.

### Params: RDW shape, typed wire

`TRALRESTDWParams` / `TRALRESTDWJSONParam` (`src/RALRESTDWParams.pas`) is the RDW-shaped façade over `TRALParams`. The value lives in a `TStream`; `ObjectDirection` decides the direction of every copy:

| | IN / INOUT | OUT / INOUT |
| --- | --- | --- |
| server | `AssignRequest` | `AppendResponse` |
| client | `AppendRequest` | `AssignResponse` |

Two things are worth knowing before editing this unit:

- **`StoreText`/`StoreStream` write the payload without touching `ObjectValue`.** Every public `SetAs*` stamps the type it just wrote, which is right when the application says "this is an integer" and wrong for the paths that only carry a value across — cloning a declared param, reading the wire, applying a `DefaultValue`. Those used to flatten every declared type to `ovString`. Use `StoreText`/`SetValue` on any new copy path.
- **`WriteToRALParam`/`ReadFromRALParam` are the only places that touch the wire.** They map `ObjectValue` → `TRALParamType` (`ObjectValueToParamType`) and use RAL's `SetTypedInteger/Int64/Double/Currency/Boolean/DateTime`, so numbers and dates travel as little-endian binary and never pass through `FloatToStr`. Text and binary have no typed form and travel as the stream. Where a value *must* become text (JSON, `AsString`), `RALRESTDWTypes` supplies invariant conversions — `RALRESTDWFloatToStr`, `RALRESTDWDateTimeToStr` and friends. Adding an `As*` that formats with the local settings reintroduces the locale bug.
- **The two sides disagree about the type more often than you would think, and the read has to absorb it.** `SetAs*` stamps the type it just wrote, so a param the event declares as `ovString` travels as a typed int32 the moment the application calls `AsInteger` on it - which the RDW `FullServer` demo does, and the receiving side still has `ovString` from its own declaration. Reading `AParam.Content` there stores the four raw bytes as if they were characters and `AsInteger` comes back 0; that is why `helloworld` answered "Param 0 = 0" to a client that had sent 10. `ReadFromRALParam` renders a typed arrival with `AParam.AsString` (RAL's invariant rendering) whenever the declared type is text. Real binary never passes there - it arrives with no type marker at all.

`toDataset` is served by `LoadFromDataSet`/`SaveToDataSet` over `TRALStorageBINLink`, the same storage `TRALDBModule` uses.

### Two binary formats, both versioned

Both use `TRALBinaryWriter` and both start with a signature and a version, because without them a mismatched pair read the next field as a length prefix and died with "stream announces more bytes than it holds".

| format | constants | written by | read by |
| --- | --- | --- | --- |
| live event list | `cEventsSignature`/`cEventsVersion` (`RALRESTDWTypes`) | `TRALRESTDWServerEvents.GetEvents` | `TRALRESTDWClientEvents.SetEvents` |
| route export | `cExportSignature`/`cExportVersion` (in `RALRESTDWModule`) | `ExportToStream` → `ExportEvents` | `ImportFromStream` |

Bump the version whenever a field moves. The export exists so routes can be published without instantiating the data module; with `AutoRoutes` it is a fallback, not the main path.

### Two handler shapes, one package

RDW 2.x hands the event result over as `const AResult: TStringList` and RDW 1.4.3 as
`var AResult: string`. This used to be the `RDW143` directive in `src/RALRESTDW.inc`, which
meant one installed package served one generation: switching rebuilt everything and broke
every wired DFM.

Both are published now, under different names - `OnReplyEvent`/`OnReplyEventByType` for the
2.x shape and `OnReplyEventStr`/`OnReplyEventByTypeStr` for 1.4.3 - and `ReplyEvent` fires
whichever is assigned. The converter picks the name when it rewrites the `.dfm`. The
directive is gone; the `.inc` stays, empty, because the units include it.

**The shape is per handler, not per file.** The RDW `FullServer` demo carries handlers of
both generations side by side in `uDMPrincipal.pas`. Deciding by file bound half the events
to the wrong signature, and because the DFM binds by name without checking, that is not a
compile error - it is an access violation on the first call. `FormaDoMetodo` looks up the
method named on the very `OnReplyEvent = ` line being rewritten.

### Where things live

| unit | what for |
| --- | --- |
| `RALRESTDWTypes` | the RDW enums, the `ObjectValue` → RAL/field-type maps, the invariant text conversions, the stream signature |
| `RALRESTDWParams` | runtime params, the wire, JSON, datasets, the `TParam` bridge |
| `RALRESTDWParamsMethods` | design-time param declaration, cloned into the runtime container |
| `RALRESTDWEvents` | the event items, `TRALRESTDWRoutes` (verbs), `ReplyEvent` |
| `RALRESTDWServerEvents` | the server component, `ExecuteEvent`, the two serializers |
| `RALRESTDWClientEvents` | the client component |
| `RALRESTDWModule` | route discovery, dispatch, export/import |
| `RALRESTDWCompat` | RDW type and enum names, plus the `StringRAL`/`IntegerRAL` aliases |
| `RALRESTDWClientSQL` | the remote dataset, RDW-shaped, over RAL's memtable (package `RALRESTDWDB`) |
| `RALRESTDWDBReg` | palette registration for the database half |
| `RALRESTDWReg` | palette, component editors, property editor |

### The database half: two seams, not one

RDW puts `TRESTDWPoolerDB` inside the server DataModule and points it at a driver
component; RAL hangs a `TRALDBModule` off the `TRALServer` and answers on a route. Three
things have to happen for a migrated project to reach its database, and each was a separate
silent failure:

1. **Somebody has to create the `TRALDBModule`.** `TRALRESTDWPoolerDB.ConfigurarModulo`
   existed and nothing called it, so `/datadm` answered 404 with everything else correct.
   `TRALRESTDWModule.RefreshRoutes` now calls the `RALRESTDWMontarBanco` hook while it has
   the DataModule instance in hand. It is a hook and not a call because `RALRESTDWPoolerDB`
   lives in `RALRESTDWDB`: the events package must not drag RAL's database link along.
2. **The link class has to be registered.** `TRALDBModule.DatabaseLink` is matched against
   `TRALDBBase.DatabaseName`, and the registration is the `initialization` of the link unit
   — `RALDBFireDAC` on Delphi, `RALDBSQLDB` on FPC. Without it in `uses` the server
   answers *DBLink Property missing* on the first query. `RALRESTDWPoolerDB` names it, so
   any project that links the shell gets it.
3. **The project's own connection code has to run.** This is the one that matters. RDW
   builds the connection in the `BeforeConnect` of the project's `TFDConnection`, per
   request, reading an `.ini` or form fields — nothing is in the `.dfm`. RAL keeps the
   connection as strings on the module and builds its own driver, so that handler would
   never fire and the server would reach Firebird with no user and no path.
   `TRALRESTDWPonteConexao` hooks `TRALDBModule.OnBeforeConnect`, which arrives with RAL's
   connection and before it opens: it creates the project's DataModule, calls **its**
   `BeforeConnect` through RTTI (`GetMethodProp`, no connection opened) and copies the
   resulting `Params` across. Reading the params once at setup is not enough and looks
   right until you try it.

**Before XE4 the database half is Zeos.** `RALRESTDW.inc` defines `RALRESTDW_ZEOS` on XE to XE3
(no FireDAC there; `RALRESTDW_ANYDAC` opts out) and any later Delphi may define it. A
`TZConnection` has no `Params`: `LerParamConexao`/`GravarParamConexao` map the names to its
properties. In a `.dpk` use `Defined(VERxxx)`, never `CompilerVersion`: it has no value yet in
the `requires` clause, and the comparison picks the wrong branch without a word. Up to 10
Seattle a literal `nil` for a method-pointer parameter of an `overload` is E2250: cast it.

**RAL 2.0 answers 403 to SQL from the client** until `AllowAnySQL` or `OnValidateSQL` says
otherwise. `TRALRESTDWPoolerDB.AllowAnySQL` (True by default) goes to the module, because the
RDW client only knows how to send its own SQL.

**A dataset of ours is born with a storage link.** RAL leaves `Storage` nil, and the server only
answers in the driver's native format when both sides run the same driver - Delphi talking to
Delphi. A client on the other compiler takes the storage branch, and with no link there it used to
crash the server; with the nil check upstream it now gets an error instead, which is no better for
whoever migrated. `TRALRESTDWClientSQL` assigns a `TRALStorageBINLink` in its constructor, which is
the format RAL itself uses for datasets and changes nothing where the native path is available -
that branch never looks at the link. This is what makes an FPC client work against a Delphi server.

**`ChangeCount` is not the pending count.** RAL leaves FireDAC's `CachedUpdates` off and
keeps pending statements in a private `TRALDBSQLCache`, so `ChangeCount` is always 0 and
the cache is unreachable from a descendant. `TRALRESTDWClientSQL` counts them itself in
`InternalPost`/`InternalDelete` — that is what `MassiveCount` reports, and what keeps
`ApplyUpdates` from calling RAL with an empty cache, which faults inside RAL. The storage
fills the dataset with `Append`/`Post` on every path that is not FireDAC's native one, so
those posts are told apart by `EnchendoDataset`: counted, the query's own rows showed up as
pending and, with `AutoCommitData`, each one called `ApplyUpdates`.

### O que o conversor troca no código, e por quê

The converter renames the **RDW-namespaced types** (`TRESTDWParams`, `TDWParams`,
`TRESTDWAuthOptionBasic`, ...) in the `.pas` as well, always - not only with `--tipos`.
It has to: the compat unit aliases them and the compiler is happy, but **the IDE
designer resolves the type name through RDW's own design package** when that is
installed, and then refuses every bound handler with *has an incompatible parameter
list* on opening the form. Measured on this machine, where `RESTDWCoreDesign.bpl` is
installed alongside ours.

That is why `RALRESTDWCompat` re-exports the native `TRALRESTDW*` names too: with the
types renamed, a converted unit still needs nothing but `RALRESTDWCompat` in its uses.
Names that are *not* RDW-namespaced (`TDataMode`, `TObjectValue`, `TTypeObject`,
`TObjectDirection`, `TSendEvent`) stay behind `--tipos`: a project may have its own.

**On Lazarus the `.lpi` has to be converted too, or nothing else matters.** Delphi takes
its units from the IDE's library path and the project declares nothing; Lazarus keeps the
package dependencies inside the project file, so a converted project still requires the
RDW packages - possibly not installed on the machine that receives it - and requires none
of ours. It does not compile, and it does not even open. `ConverterLPI` rewrites only what
sits between `<RequiredPackages>` and `</RequiredPackages>`, in bytes and line by line:
anything with `Driver` or `Link` in the name becomes `RALRESTDWDB`, anything with `Socket`
or `Shell` becomes the chosen engine's shell package (`PacoteCasca`, today only
`RALRESTDWIndy`), everything else becomes `RALRESTDW` - which is added whenever any RDW
package left, since the events, the client and the DataModule all live there. The client
side needs the engine package just as much as the server: it is what registers the RAL
engine in the executable. Three details are not optional:

- **Every generation is recognised by prefix**, and there are four of them because RDW has
  been renamed four times: `RESTDW…`, `RESTDataWare…`, `RestEasyObjects…` (what it was
  called before REST Dataware - `resteasyobjectscore` is still what a 1.4 project from that
  era depends on) and `RESTDriver…` (the drivers spelled without the DW: `RESTDriverFD`,
  `RESTDriverZEOS`, `RESTDriverUniDAC`). A closed list would go stale on the next RDW
  release - Phoenix alone ships seventeen package names. What must **not** match is
  `TntUnicodeVcl`, which ships inside the RDW repo but belongs to a third party: removing it
  breaks whoever uses those controls.
- **The old core carried the transport inside it.** `resteasyobjectscore` and
  `RestDatawareCORE` register `TRESTServicePooler` and `TDWClientREST` in the package
  itself; only in 2.x did the transport move out to a sockets package. So that one package
  maps to **two** of ours - the engine shell *and* `RALRESTDW` - which is why the mapping
  fills a list instead of returning one name. Mapping it to the base alone leaves the
  project with no engine at all.
- **`RALRESTDWDB` is decided by what the project uses, not by which package left.** A thin
  client with a `TRESTDWClientSQL` depends on no driver package, and its shell still lives
  in `RALRESTDWDB`. `ExaminarProjeto` - the pre-pass that already looks for the DataModule
  class - answers that for the whole folder into `FUsaBanco`, because the `.lpi` may be
  converted before the `.pas` that uses the component. Watch out when testing this one: the
  three Lazarus packages all write their units to the same `pkg/lazarus/lib/$(TargetCPU)-$(TargetOS)`,
  so depending on any one of them puts the other two's units on the search path and a
  missing dependency still compiles here.
- **Both file formats must survive.** Lazarus writes the list either as repeated `<Item>`
  or, older, as `Count="N"` with `<Item1>…<ItemN>`, and it picks how to *read* by whether
  that `Count` attribute exists (`TXMLConfig.IsLegacyList`). Converting one into the other
  would make an older IDE read zero packages, so the file keeps the shape it came with,
  with the items renumbered and the `Count` rewritten.
- **When the transport has no shell here** - an engine other than Indy, or
  `--sem-transporte` - the RDW transport package **stays**, with a warning. Removing it
  while its class is still in the `.lfm` would trade a project that compiles for one that
  does not.

A `uses` item can arrive with a directive glued to it: the Lazarus `FullServer` demo has
an `ENDIF` stuck to `uRESTDWDataUtils` in the implementation clause. `PartirItemUses`
splits the directives off both ends so the name can be recognised; the unit goes and **the
directives stay**, carried onto the next item that survives, or onto the end of the last
one. Dropping an `ENDIF` along with its unit leaves the `IFDEF` above it unterminated.

What a Lazarus project still cannot do is reach its database: only `TRESTDWFireDACDriver`
has a shell, so `TRESTDWLazarusDriver`, `TRESTDWZeosDriver` and the ten other driver
components are reported by name in `cSemEquivalente` and left alone. The base class
(`TRALRESTDWDriverBase`) is already driver-agnostic - it reads the connection's `Params`
by RTTI - so the shells are cheap to add; what they need is a native Lazarus server to be
tested against.

## Traps

- **On RAL 2.0 the server's CORS, cipher, compression and path traversal are plugins** (RAL 1.3 took `CORSOptions`, `CriptoOptions`, `CompressType` and `Security` off `TRALServer`). The pooler keeps the RDW properties and creates its own plugins from them (`RALRESTDWApplyServerCripto`, `RALRESTDWApplyCompress`, `RALRESTDWApplyCORS`, `RALRESTDWApplyPathTraversal` in `RALRESTDWOptions`): owned by the server, so they die with it and never reach a `.dfm`, and only plugins with that owner are touched - a plugin the user linked by hand is left alone. The compression plugin is always there, because a 2.0 server without one neither compresses nor checks `Content-Encoding`, and the RDW pooler always followed the client's `Accept-Encoding`. A new shell for another engine calls the same functions.
- **A lone body param travels without its name.** PascalRAL's `EncodeBody` skips multipart when there is exactly one body param and sends the raw value; the name arrives as `ral_body`. This bit both directions — `getevents` sends only `servereventname` when `AccessTag` is empty, and a handler returning just text answers with only `cUndefined`. Both sides now read in two steps (by name, then `Body`). Its own `CLAUDE.md` says not to "fix" this in RAL, so any new param that can travel alone needs the same two-step read.
- **The database half needs a PascalRAL from 2026-09-12 or later.** Five defects in RAL's own database code stood between a migrated project and a working query, and all five are fixed upstream now: `GetQueryParams` read `TParam.Size` with `GetInt64Prop` and killed **any query with a parameter** under `$R+` (which the IDE turns on for every Debug build); `TRALDBModule.OpenSQLResponse` used the client's storage link without a nil check and **took the server down** when the client sent none; `CreateStorage` asked a nil class for its `ClassName` while reporting that very problem; the four storage formats let a read-only field - `count(*)`, a computed column - refuse its assignment and lose the whole row; and FPC's `TRALDBBufDataset` kept the fields of the previous statement when the SQL changed. On an older RAL the symptoms come back exactly as described, and none of them has a workaround on this side.
- **Only `Open` is asynchronous.** `TRALDBConnection` posts `ExecSQL` and `ApplyUpdates`
  with `ebSingleThread`, so their callback has already run when `inherited` returns;
  only `OpenRemote` is threaded. Waiting for those two through `CheckSynchronize` meant
  nothing ever arrived and the wait ran the full `RequestTimeout` - thirty seconds of
  frozen window on every `ExecSQL`, with the command already executed. `ExecSQL` and
  `ApplyUpdates` now mark the response done before calling `WaitResponse`, which is
  still called because it is what raises the stored error in the caller's context.
- **`ApplyUpdates` posts the open edit first, and that `Post` calls back into it.** In a
  grid the record sits in `dsEdit` until the user leaves the row, and the project's
  button calls `ApplyUpdates` straight away: without the `Post` the change on screen
  never became a pending statement and the next `Open` brought back the old value. RDW
  posts it too. But `CommitOnChange` - which the `FullClient` demo turns on through
  `AutoCommitData` - makes `InternalPost` call `ApplyUpdates` again, so the order of the
  two lines is load-bearing: the `FApplying` guard has to be raised **before** the
  `Post`, or it is `ApplyUpdates` -> `Post` -> `InternalPost` -> `ApplyUpdates` until the
  stack blows. And the reverse call needs its own flag (`FEmPost`): arriving from inside
  `InternalPost` the state is still `dsInsert`, so posting again re-enters the `Post`
  that is running - access violation on the first inserted row.
- **The DB calls are async in RAL and synchronous here.** `TRALDBConnection` posts `Open`/`ExecSQL`/`ApplyUpdates` with a callback and `ebMultiThread`, so they return before the answer exists. `TRALRESTDWClientSQL.WaitResponse` pumps `CheckSynchronize` until the callback lands, because RDW's are synchronous and ported code reads `RecordCount` on the next line. It re-enters: the callback calls `SetActive` again, and `FWaiting` is what keeps that from waiting on itself. `ThreadRequest` opts back out.
- **An error raised inside the callback escapes the caller's `try..except`.** That is why `InternalError` only *stores* the message and `WaitResponse` raises it - in the context of whoever called `Open`.
- **A failure has two ways to arrive, and both count.** It is an exception when `RaiseErrors` is on and a message stored by `InternalError` when it is off, so any place that reports a failure has to look at both - `ComErro` is the one that does, for `ExecSQL(var AError)`, `ApplyUpdates(var AError)` and `AplicarPendentes`. Reading only the exception meant that **turning `RaiseErrors` off made every database refusal disappear**: the function answered True with an empty error and the caller went on believing it had written. In RDW `RaiseErrors` decides whether there is an exception, not whether the error is reported. `Open`, `Post` and `Delete` have nowhere to return one, so they leave it in the public `LastError`, which every operation clears as it starts. Measured with a harness that provokes a failure in each operation, in both modes: nothing is silent now.
- **Clear the stored error where the request starts, never where the wait starts.** `WaitResponse` used to begin with `FLastError := ''`, which is right only while everything is asynchronous. `ExecSQL` and `ApplyUpdates` go with `ebSingleThread`: the callback - and with it `InternalError` - has already run inside `inherited`, so the wait wiped the message before raising it and **every failed statement came back as success**. A migrated project reading `ApplyUpdates(var AError)` then saw True with an empty error and nothing written. `IniciarRequisicao` resets both flags at the three dispatch points instead. Surfacing these errors is RDW parity, and it is loud: `ExecSQL` of a SELECT now answers `-310 Cannot execute command returning result sets`, because that is what FireDAC on the server says.
- **`RootPath` is a folder on disk, not a URL prefix.** RDW serves static files from it
  (`IncludeTrailingPathDelimiter(FRootPath) + file`). Mapping it to the module's `Domain`
  looked reasonable and broke every route in the `FullServer` demo, which does
  `RootPath := ExtractFilePath(Application.ExeName)`. It feeds a `TRALWebModule.DocumentRoot`
  now; that module only claims a request when a matching file exists inside the folder, so
  it never shadows an event route.
- **A lone OUT param comes back without its name.** The same trap as the request side:
  PascalRAL skips multipart for a single body param, so `AResponse.ParamByName('result')`
  finds nothing and the value was dropped in silence — `servertime` answered empty with
  the server perfectly correct. `AssignResponse` falls back to `Body` when exactly one OUT
  param was declared and none matched by name.
- **`SendEvent`'s `ANativeResult` is the response body**, as in RDW (`TReplyOK` normally,
  the handler's raw text in `dmRaw`). It used to carry the status code, which the demos
  then showed on screen.
- **RAL's memtable cannot be opened without a connection, so `OpenJson` does not work.**
  `TRALDBFDMemTable.SetActive` raises *Connection not set* when `RALConnection` is nil and
  goes to the server when it is not; there is no local path, and `CreateDataSet` needs one.
  RDW's `OpenJson` is purely local - parse a JSON an API returned and show it. The fix is one
  line in PascalRAL: in the nil-connection
  branch of `SetActive`, call `inherited` instead of raising. Until then `OpenJson` raises a
  message naming the cause rather than passing RAL's along. Do not "fix" it here by
  assigning a throwaway connection - that reaches the server and comes back 404, which was
  measured, not guessed.
- **`ItemsString['x']` returns nil** when the param is not there — same as RDW, deliberately. Every new consumer needs the nil check.
- **Do not subclass `TRALRESTDWServerEvents` without passing the item class.** `TRALRESTDWEventList.Create` takes `AItemClass` now; it used to pick it by comparing the owner's class *name* with a literal, which silently gave a descendant items with no handlers.
- **`CreateDWParams` allocates and the caller owns the object.** It nils the `var` first, so an unknown event is detectable, but nothing frees it for you.
- **The data module is created per request.** Anything expensive in its `OnCreate` runs on every call. That is the RDW semantic, and it is what makes handlers thread-safe.
- **`exemplo/lazarus/cliente` has not been compiled.** Only the Delphi side was validated.

## Repo conventions

Code and `///` comments are in English; the comments that explain a decision inside a method are in Portuguese, matching the commit language. Commit messages are in Portuguese and every line is a `- ` bullet — the first bullet *is* the subject, there is no subject/body split and no Conventional Commits. Work happens on `dev`; `main` is the release branch. Remote is `OpenSourceCommunityBrasil/RESTDW2RAL`. Naming follows PascalRAL: `F` fields, `A` arguments, `v` locals.

There is a `.gitignore` covering build output and IDE session files, but no `.gitattributes`, no hooks and no CI. The demo project files (`exemplo/**/*.dproj`, `*.lps`) are ignored on purpose: opening the `.dpr` or `.lpi` recreates them, and what the IDE writes carries the machine's whole installed-package list. The package project `pkg/delphi/RALRESTDW.dproj` is tracked and must stay so. Every tracked file is CRLF, `.md` included — `sed -i` and `perl -pi` under Git Bash write LF back and turn the diff into the whole file, so normalize before committing. There is no Python on this machine; `perl` is the scripting tool that works.

A new unit has to be registered in four places or one compiler silently misses it: `pkg/delphi/RALRESTDW.dpk` (`contains`), the `.dproj` `<DCCReference>` list, `pkg/lazarus/RALRESTDW.lpk` (`<Files>`), and the Lazarus-generated `pkg/lazarus/RALRESTDW.pas`.

Component glyphs: Delphi reads `pkg/delphi/RALRESTDW.dcr`, regenerated by `assets/src/_gerardcr.bat`; Lazarus reads `pkg/lazarus/RALRESTDW.lrs`, included by `RALRESTDWReg.pas` under `{$IFDEF FPC}`.
