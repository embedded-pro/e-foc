# Changelog

## [4.1.0](https://github.com/embedded-pro/e-foc/compare/v4.0.0...v4.1.0) (2026-12-28)


### Features

* Add the E-FOC-G474 drive board ([#817](https://github.com/embedded-pro/e-foc/issues/817)) ([b5f6b17](https://github.com/embedded-pro/e-foc/commit/b5f6b17c53f547ff60c89542fd8400b812cd7465))
* Cut the gates in hardware on over-current (NUCLEO-G474RE) ([#788](https://github.com/embedded-pro/e-foc/issues/788)) ([4b97c8d](https://github.com/embedded-pro/e-foc/commit/4b97c8d6bdac2d33be344bea2eeca32b290dd87f))
* Stop the motor with an enable input and an external fault input ([#823](https://github.com/embedded-pro/e-foc/issues/823)) ([91e3b7b](https://github.com/embedded-pro/e-foc/commit/91e3b7b674e86c30fe775a6393ee958cbeefd203))


### Bug Fixes

* Abandon a start still being prepared when the CAN client is lost ([#770](https://github.com/embedded-pro/e-foc/issues/770)) ([5de5235](https://github.com/embedded-pro/e-foc/commit/5de5235fb528abdfc5c1998b03d38be9cb474840))
* Brake a reversing position profile at its deceleration limit ([#775](https://github.com/embedded-pro/e-foc/issues/775)) ([55dd241](https://github.com/embedded-pro/e-foc/commit/55dd241093db2aef35f3679f127e2c144992df02))
* Broadcast every entry into Fault on CAN ([#778](https://github.com/embedded-pro/e-foc/issues/778)) ([683e05e](https://github.com/embedded-pro/e-foc/commit/683e05e2bf0883d0019886f2f01ebc1c2f7904cb))
* Carry opposite currents in the two phases left by an open phase ([#787](https://github.com/embedded-pro/e-foc/issues/787)) ([87b7837](https://github.com/embedded-pro/e-foc/commit/87b7837ea5225208ffc4e10bbd0a7560ea034374))
* Clamp the speed that the Cascade P position law asks for ([#776](https://github.com/embedded-pro/e-foc/issues/776)) ([0e52c52](https://github.com/embedded-pro/e-foc/commit/0e52c5236eca7daea872aa198001de0dac109896))
* Drop the cogging map when an identification finds other pole pairs ([#777](https://github.com/embedded-pro/e-foc/issues/777)) ([905f627](https://github.com/embedded-pro/e-foc/commit/905f6274766bd1223951edf05a81b0b293d6884f))
* Keep the bridge off after an identification leaves its current envelope ([#772](https://github.com/embedded-pro/e-foc/issues/772)) ([72237de](https://github.com/embedded-pro/e-foc/commit/72237de5fac0c73d6f653f2695e1719801dc9821))
* Let the LQI speed law leave saturation when the command reverses ([#771](https://github.com/embedded-pro/e-foc/issues/771)) ([0294c2f](https://github.com/embedded-pro/e-foc/commit/0294c2f41b3064d00a11a88a977faa87431c075d))
* Let the plant's load torque hold a rotor at rest instead of turning it ([#785](https://github.com/embedded-pro/e-foc/issues/785)) ([a505530](https://github.com/embedded-pro/e-foc/commit/a505530c4717fc7a9e126bf355ab82ea493050cf))
* Let the speed laws see a lowered current limit ([#780](https://github.com/embedded-pro/e-foc/issues/780)) ([a251f58](https://github.com/embedded-pro/e-foc/commit/a251f5828d8df41f6eddb74065c1da7ed0ed8647))
* Refuse an outer-loop bandwidth that the sample rate cannot support ([#782](https://github.com/embedded-pro/e-foc/issues/782)) ([df43c03](https://github.com/embedded-pro/e-foc/commit/df43c03728053394edc5497dfffad6818a0b2385))
* Refuse current-loop tunings that oscillate with one period of duty delay ([#783](https://github.com/embedded-pro/e-foc/issues/783)) ([1c28db9](https://github.com/embedded-pro/e-foc/commit/1c28db96798214eb97be2d44e91830d2d162213d))
* Report a missing phase when the rotor never settles ([#786](https://github.com/embedded-pro/e-foc/issues/786)) ([627affa](https://github.com/embedded-pro/e-foc/commit/627affa324834b5d1c351eefb76703e8bb9cc2f6))
* Report an online estimate only once it has settled ([#784](https://github.com/embedded-pro/e-foc/issues/784)) ([bbae89e](https://github.com/embedded-pro/e-foc/commit/bbae89ee33ddfb2e2fd20e7b507ed81cbe4da149))
* Settle the LQI position law under a lowered current limit ([#810](https://github.com/embedded-pro/e-foc/issues/810)) ([35c2776](https://github.com/embedded-pro/e-foc/commit/35c2776ebc3064c9b00c9f2aa7043994614ccab4))
* Start a quick stop from the current that already flows ([#781](https://github.com/embedded-pro/e-foc/issues/781)) ([457077e](https://github.com/embedded-pro/e-foc/commit/457077e72dccb9f33974d81678849ba34245597a))
* Stop releasing the NUCLEO-H563ZI stub as supported firmware ([#769](https://github.com/embedded-pro/e-foc/issues/769)) ([584f3e2](https://github.com/embedded-pro/e-foc/commit/584f3e28cbc7f4aa141664a3f7dd525322fb7fe2))
* Stop using a limit that could not be stored ([#779](https://github.com/embedded-pro/e-foc/issues/779)) ([7940bfc](https://github.com/embedded-pro/e-foc/commit/7940bfc934b9c21b71319f0e664b109f0a71c705))


### Documentation

* Call the position gain limit a damping guideline ([#793](https://github.com/embedded-pro/e-foc/issues/793)) ([6ba89e1](https://github.com/embedded-pro/e-foc/commit/6ba89e166ebd37f051c22d47a02fcac69deec050))
* Correct the cost of a virtual call ([#791](https://github.com/embedded-pro/e-foc/issues/791)) ([35239ca](https://github.com/embedded-pro/e-foc/commit/35239ca5253e009392d5497ebac504e18d160e79))
* Correct the sign of the current phasor ([#795](https://github.com/embedded-pro/e-foc/issues/795)) ([0dd4199](https://github.com/embedded-pro/e-foc/commit/0dd4199b52d9ead3416745243497f4ac32f23f32))
* Draw the alignment settling test as the firmware does it ([#790](https://github.com/embedded-pro/e-foc/issues/790)) ([743ff17](https://github.com/embedded-pro/e-foc/commit/743ff173bb1cd397367a279fd55fd7c2bd8b00bb))
* Include the pole pairs in the alignment frequency ([#789](https://github.com/embedded-pro/e-foc/issues/789)) ([ff6a2ea](https://github.com/embedded-pro/e-foc/commit/ff6a2ea63ea173d350d21eba8cf958454bc21e9d))
* Index the friction offset as the first parameter ([#798](https://github.com/embedded-pro/e-foc/issues/798)) ([4ccbd20](https://github.com/embedded-pro/e-foc/commit/4ccbd2026c8dd35bf058652bea4bd282af09a085))
* List the motion profile in the theory index ([#808](https://github.com/embedded-pro/e-foc/issues/808)) ([15ff87e](https://github.com/embedded-pro/e-foc/commit/15ff87e78e29e0241cf2b44b75eb84ee9f1aa007))
* Name the baseline position law a PI ([#794](https://github.com/embedded-pro/e-foc/issues/794)) ([2685416](https://github.com/embedded-pro/e-foc/commit/2685416e0c8625daa9b5efe8bfa93ff9354255e2))
* Name the covariance trace as the convergence measure ([#797](https://github.com/embedded-pro/e-foc/issues/797)) ([a930afb](https://github.com/embedded-pro/e-foc/commit/a930afbdcab8dfb169c733d1e64a0d01395aee27))
* Reduce the README to the essentials ([#757](https://github.com/embedded-pro/e-foc/issues/757)) ([8e447c8](https://github.com/embedded-pro/e-foc/commit/8e447c847fd378787b6feae970892332dfa1f2ee))
* Say that the bus voltage is tracked ([#804](https://github.com/embedded-pro/e-foc/issues/804)) ([22a6e7e](https://github.com/embedded-pro/e-foc/commit/22a6e7e584a239efbff6329962273b678a88203d))
* Say that the encoder index is used ([#805](https://github.com/embedded-pro/e-foc/issues/805)) ([9975e4b](https://github.com/embedded-pro/e-foc/commit/9975e4b13e067b0be831b94c84efec63c82bb7d7))
* Say what the Telemetry panel shows ([#807](https://github.com/embedded-pro/e-foc/issues/807)) ([517b770](https://github.com/embedded-pro/e-foc/commit/517b770a55bf4dd2802b65f402989d3fdb2beba1))
* Say which boards report their protection status ([#806](https://github.com/embedded-pro/e-foc/issues/806)) ([4521655](https://github.com/embedded-pro/e-foc/commit/4521655e152d4ed259b334616c43a4a68d1d3709))
* Separate the deadbeat DC gain from its static error ([#801](https://github.com/embedded-pro/e-foc/issues/801)) ([4527702](https://github.com/embedded-pro/e-foc/commit/4527702220b8affa3adaf21aec2477a092a7262c))
* Show where a constant load torque goes ([#799](https://github.com/embedded-pro/e-foc/issues/799)) ([a8cec1e](https://github.com/embedded-pro/e-foc/commit/a8cec1e5ca813f1763004dffedc5d52e1ce51336))
* Size the sliding-mode gain from its stability limit ([#802](https://github.com/embedded-pro/e-foc/issues/802)) ([cf01cca](https://github.com/embedded-pro/e-foc/commit/cf01cca884633d898b55faf10a36142c1ef4ba38))
* State one bias for the identified inductance ([#796](https://github.com/embedded-pro/e-foc/issues/796)) ([987ebc3](https://github.com/embedded-pro/e-foc/commit/987ebc3d11f97c4aa70f253ab0f208929619a713))
* State one memory window for the mechanical estimator ([#800](https://github.com/embedded-pro/e-foc/issues/800)) ([14a9f24](https://github.com/embedded-pro/e-foc/commit/14a9f24b8f9b25aee377ff98b114a92ce3c3691a))
* State that the watchdog's power-stage cut is only inspected ([#816](https://github.com/embedded-pro/e-foc/issues/816)) ([d1f2f32](https://github.com/embedded-pro/e-foc/commit/d1f2f32d6864d8f212b1351799da33ce883f3435))
* Use the default speed bandwidth in the cogging example ([#803](https://github.com/embedded-pro/e-foc/issues/803)) ([65aaa53](https://github.com/embedded-pro/e-foc/commit/65aaa5310b775460a222459c841ec5b047086b27))
* Use the real crossover of the speed loop ([#792](https://github.com/embedded-pro/e-foc/issues/792)) ([16c3db0](https://github.com/embedded-pro/e-foc/commit/16c3db0778b207b3a1e9b072b865b93c05510c34))


### Build System

* **deps:** Bump infra/can-lite from `63c6348` to `2c3c006` ([#766](https://github.com/embedded-pro/e-foc/issues/766)) ([faec33e](https://github.com/embedded-pro/e-foc/commit/faec33e923cad1d7f8e1d3e048f7f6cf7bdbf593))
* **deps:** Bump infra/e-foc-protocol from `81627d1` to `091156c` ([#763](https://github.com/embedded-pro/e-foc/issues/763)) ([9db18a7](https://github.com/embedded-pro/e-foc/commit/9db18a7ce23f84de625fff5267f3e445bbdf9ddd))
* **deps:** Bump infra/hal/st from `752ab00` to `795f10e` ([#761](https://github.com/embedded-pro/e-foc/issues/761)) ([e869a2a](https://github.com/embedded-pro/e-foc/commit/e869a2ae58c075cdf5d946acd620f14271a633ef))
* **deps:** Bump infra/hal/st from `795f10e` to `71e6b8c` ([#767](https://github.com/embedded-pro/e-foc/issues/767)) ([a88b2db](https://github.com/embedded-pro/e-foc/commit/a88b2db7b09408c121a91bcc35ea58a0bee1924b))
* **deps:** Bump infra/hal/ti from `34d95ed` to `741fb53` ([#764](https://github.com/embedded-pro/e-foc/issues/764)) ([25ff5ac](https://github.com/embedded-pro/e-foc/commit/25ff5ace1bce054545e9b7625c09cdc39082bf7a))
* **deps:** Bump infra/hal/ti from `78d5dcb` to `34d95ed` ([#760](https://github.com/embedded-pro/e-foc/issues/760)) ([e759860](https://github.com/embedded-pro/e-foc/commit/e7598602149f9ce02d6fd13cdcaf5e8238ebcc67))
* **deps:** Bump infra/numerical-toolbox from `561a006` to `3c90a31` ([#765](https://github.com/embedded-pro/e-foc/issues/765)) ([417a9f5](https://github.com/embedded-pro/e-foc/commit/417a9f505433d7b9b5029cf476e40c73bea8323e))
* **deps:** Bump the patch-minor-action-updates group with 2 updates ([#762](https://github.com/embedded-pro/e-foc/issues/762)) ([a7870e3](https://github.com/embedded-pro/e-foc/commit/a7870e3213a77f909dec2147eb8ef4f114e1b455))
* **deps:** Bump the patch-minor-action-updates group with 2 updates ([#820](https://github.com/embedded-pro/e-foc/issues/820)) ([74a5337](https://github.com/embedded-pro/e-foc/commit/74a533736e87544572c09567279617f241f83af6))
* **deps:** Bump the patch-minor-action-updates group with 6 updates ([#768](https://github.com/embedded-pro/e-foc/issues/768)) ([9f8a18c](https://github.com/embedded-pro/e-foc/commit/9f8a18c45c977a82c691f6e288b86150b4b1a5f5))
* Move embedded-infra-lib to the flash sector address fix ([#819](https://github.com/embedded-pro/e-foc/issues/819)) ([3dc39ed](https://github.com/embedded-pro/e-foc/commit/3dc39ed4c252513198d6b806e2cde2e04b5e0bc1))

## [4.0.0](https://github.com/embedded-pro/e-foc/compare/v3.0.0...v4.0.0) (2026-11-28)


### ⚠ BREAKING CHANGES

* **position:** a position setpoint is no longer taken modulo one turn unless positionCircular is set, and the reported position counts turns.

### Features

* **position:** Multi-turn position, linear by default, with a circular mode ([#718](https://github.com/embedded-pro/e-foc/issues/718)) ([401d0c7](https://github.com/embedded-pro/e-foc/commit/401d0c7b6c40396922948ffc894f35f9e8c8c4c3))
* **virtual_motor:** A virtual motor reads a text plant description ([#723](https://github.com/embedded-pro/e-foc/issues/723)) ([e4b2d84](https://github.com/embedded-pro/e-foc/commit/e4b2d84529f6b52506823a90e077f215db86af93))
* **virtual_motor:** Compensate the shaft drive for the sender's lag ([#725](https://github.com/embedded-pro/e-foc/issues/725)) ([586f7c9](https://github.com/embedded-pro/e-foc/commit/586f7c9dd29029c556d88fe8ae34b7467a9ea228))
* **virtual_motor:** Drive the shaft at a speed sent over the plant port ([#724](https://github.com/embedded-pro/e-foc/issues/724)) ([d71ea8e](https://github.com/embedded-pro/e-foc/commit/d71ea8e75d40aa6a3ba56ee75e783fb13a9033ae))


### Bug Fixes

* Answer busy to IdentifyElectrical during start-up writes ([#747](https://github.com/embedded-pro/e-foc/issues/747)) ([24f61dc](https://github.com/embedded-pro/e-foc/commit/24f61dca2a7a450ef81bac71b343c7358e7966d1))
* Answer busy to Start while a write is outstanding ([#751](https://github.com/embedded-pro/e-foc/issues/751)) ([c69abb8](https://github.com/embedded-pro/e-foc/commit/c69abb80dc60baa41db8a79964d0eb00e8592e62))
* Answer invalidState to a state refusal of Align ([#756](https://github.com/embedded-pro/e-foc/issues/756)) ([33f0834](https://github.com/embedded-pro/e-foc/commit/33f0834c2384becafc81bf5e5e275a805bb733ec))
* Answer the staged version after the staged pack is read ([#753](https://github.com/embedded-pro/e-foc/issues/753)) ([68a17c1](https://github.com/embedded-pro/e-foc/commit/68a17c18c6470dde0ee6715558ce57947d902b08))
* **virtual_motor:** Can-lite with the virtual hub fixes ([#720](https://github.com/embedded-pro/e-foc/issues/720)) ([0984eec](https://github.com/embedded-pro/e-foc/commit/0984eec6d65c987242e9e3c2ce22051c265137d4))


### Documentation

* **agents:** Remove stale agent instructions ([#754](https://github.com/embedded-pro/e-foc/issues/754)) ([d782d53](https://github.com/embedded-pro/e-foc/commit/d782d5308b8175483fe15eb100bdd9013ba30bb6))
* Correct the staging-slot sector count and explain the record size ([#745](https://github.com/embedded-pro/e-foc/issues/745)) ([6a491b0](https://github.com/embedded-pro/e-foc/commit/6a491b0cda6f4eb961c689564e81a046d8f5b614))
* Design documents describe the component, not code or hardware ([#742](https://github.com/embedded-pro/e-foc/issues/742)) ([5a902f0](https://github.com/embedded-pro/e-foc/commit/5a902f024794f1a351f88da5dae23735e125078c))
* Shorten theory, verification and architecture sentences to ASD-STE100 limits ([#744](https://github.com/embedded-pro/e-foc/issues/744)) ([f967c53](https://github.com/embedded-pro/e-foc/commit/f967c530db89e40b886f9219895e77fc3708e7fa))
* Two-sided PDF layout, verification_and_validation folder, documentation zip ([#730](https://github.com/embedded-pro/e-foc/issues/730)) ([42ee46f](https://github.com/embedded-pro/e-foc/commit/42ee46ff7370b5e3137ceaf6a7f4d46b8c6c3b6c))
* **virtual_motor:** The shaft drive carries the load torque ([#728](https://github.com/embedded-pro/e-foc/issues/728)) ([d20a58f](https://github.com/embedded-pro/e-foc/commit/d20a58f457634df4b4796dd5a7d780852c971174))


### Build System

* Bump embedded-infra-lib and give the status journal two sectors ([#750](https://github.com/embedded-pro/e-foc/issues/750)) ([fc36d7d](https://github.com/embedded-pro/e-foc/commit/fc36d7dd373423702e8fee9231af098c10a339f5))
* **deps:** Bump infra/can-lite from `e7de96e` to `cd2072e` ([#734](https://github.com/embedded-pro/e-foc/issues/734)) ([ed45f1b](https://github.com/embedded-pro/e-foc/commit/ed45f1b8e14511e23dc4849e6e6d0525295f8b61))
* **deps:** Bump infra/e-foc-protocol from `0b16ccc` to `afb2d0e` ([#735](https://github.com/embedded-pro/e-foc/issues/735)) ([352b72e](https://github.com/embedded-pro/e-foc/commit/352b72ecf9d4534a7d90fb97bf42344e2e160fe0))
* **deps:** Bump infra/hal/st from `079cb3b` to `f838aee` ([#732](https://github.com/embedded-pro/e-foc/issues/732)) ([c3faefb](https://github.com/embedded-pro/e-foc/commit/c3faefbeaded6bc3805eb9b9f3edb4bad13543ce))
* **deps:** Bump infra/hal/st from `36ca0ac` to `079cb3b` ([#721](https://github.com/embedded-pro/e-foc/issues/721)) ([0948390](https://github.com/embedded-pro/e-foc/commit/09483908a0a1c335466fac2f812371bb10c0f002))
* **deps:** Bump infra/hal/ti from `67f9a0b` to `15b5cdb` ([#733](https://github.com/embedded-pro/e-foc/issues/733)) ([46935f6](https://github.com/embedded-pro/e-foc/commit/46935f6124ae9c58262db69eccff8b64d5c951a7))
* **deps:** Bump the patch-minor-action-updates group across 1 directory with 3 updates ([#736](https://github.com/embedded-pro/e-foc/issues/736)) ([09f6843](https://github.com/embedded-pro/e-foc/commit/09f68434b81f8ca5a4009e2f3e65f7919a079952))
* **deps:** Bump the patch-minor-action-updates group with 2 updates ([#722](https://github.com/embedded-pro/e-foc/issues/722)) ([279cd70](https://github.com/embedded-pro/e-foc/commit/279cd704746e36ab86712f85bc9a485510800f48))


### Continuous Integration

* **release:** Ship every EK-TM4C1294XL image inside the board's firmware archive ([#731](https://github.com/embedded-pro/e-foc/issues/731)) ([507391d](https://github.com/embedded-pro/e-foc/commit/507391dc73091dbddd09eb25353b33666695f09d))
* Use embedded-devcontainer 7.5.1 ([#738](https://github.com/embedded-pro/e-foc/issues/738)) ([68b7ee4](https://github.com/embedded-pro/e-foc/commit/68b7ee4e3ade75fe0acf9538c1726569c3753855))

## [3.0.0](https://github.com/embedded-pro/e-foc/compare/v2.0.1...v3.0.0) (2026-11-12)


### ⚠ BREAKING CHANGES

* **nvm:** one record path, no unused operations or fields ([#660](https://github.com/embedded-pro/e-foc/issues/660))
* **can:** contract 3.0 — one form per command ([#659](https://github.com/embedded-pro/e-foc/issues/659))

### Features

* **can_commander:** Mark virtual motors and launch the Virtual Motor app ([#699](https://github.com/embedded-pro/e-foc/issues/699)) ([c60741c](https://github.com/embedded-pro/e-foc/commit/c60741cd98f68d19ee51ab3a33b8d082a61f7e6b))
* **can_commander:** Reach virtual motors as virtual:&lt;bus&gt; ([#689](https://github.com/embedded-pro/e-foc/issues/689)) ([dc8416e](https://github.com/embedded-pro/e-foc/commit/dc8416ed922714272f81136058f5409b851e6758))
* **can-commander:** Choose the recalibration mode, show the model in use, recalibrate and reset it ([#650](https://github.com/embedded-pro/e-foc/issues/650)) ([a64dc1c](https://github.com/embedded-pro/e-foc/commit/a64dc1c67804c9d0d3b14b7def1138433c4071d6))
* **can:** Contract 3.0 — one form per command ([#659](https://github.com/embedded-pro/e-foc/issues/659)) ([d4de54a](https://github.com/embedded-pro/e-foc/commit/d4de54a69c89e93dbf2fb3f3711dbb95410acf38))
* **can:** Float32 setpoints and telemetry, and torque in N·m ([#657](https://github.com/embedded-pro/e-foc/issues/657)) ([e98bb32](https://github.com/embedded-pro/e-foc/commit/e98bb329d2250b92cc56cedc7b1d53c0d47c46e6))
* Correct the ADC sampling skew between phases ([#688](https://github.com/embedded-pro/e-foc/issues/688)) ([1861d64](https://github.com/embedded-pro/e-foc/commit/1861d64e021db83b1abf7ae5e122bc222b336dd2))
* **foc:** Advance the inverse Park angle by the duty and PWM hold delay ([#655](https://github.com/embedded-pro/e-foc/issues/655)) ([380dd8f](https://github.com/embedded-pro/e-foc/commit/380dd8f9330a21b496678b40e172e50c6002db4d))
* **foc:** Coulomb friction feed-forward from the calibrated dry friction ([#653](https://github.com/embedded-pro/e-foc/issues/653)) ([9187bad](https://github.com/embedded-pro/e-foc/commit/9187bad4a6815723b46168e93c8fe6913c0ba5a3))
* **position:** Jerk-limited S-curve motion profile ([#715](https://github.com/embedded-pro/e-foc/issues/715)) ([64e5c16](https://github.com/embedded-pro/e-foc/commit/64e5c16be560696a28040894905eb9fc9586e03d))
* **position:** Trapezoidal motion profile with velocity and acceleration feed-forward ([#714](https://github.com/embedded-pro/e-foc/issues/714)) ([27b3526](https://github.com/embedded-pro/e-foc/commit/27b3526c4b2431a9d3013a43ba4f7bcb863fa594))
* **services:** Status LEDs for running, commissioning and latched faults ([#656](https://github.com/embedded-pro/e-foc/issues/656)) ([59101cf](https://github.com/embedded-pro/e-foc/commit/59101cfe6c8d89f3ff8c1e600d93fefd4b8b1a1f))
* **state-machine:** A quick stop decelerates the rotor under control and leaves the drive Ready ([#627](https://github.com/embedded-pro/e-foc/issues/627)) ([26367f5](https://github.com/embedded-pro/e-foc/commit/26367f51bb7b2171c848a83ada74ece13ca7dddf))
* **state-machine:** Report whether the position reference is the commissioned one and optionally require it in position mode ([#652](https://github.com/embedded-pro/e-foc/issues/652)) ([7f1863d](https://github.com/embedded-pro/e-foc/commit/7f1863dd2cbfb3f7e64adabba89639fac3ad6127))
* **virtual_motor:** Add the e-foc Virtual Motor app to run and disturb virtual motors ([#695](https://github.com/embedded-pro/e-foc/issues/695)) ([ff01277](https://github.com/embedded-pro/e-foc/commit/ff01277b9627530fd65a4b79d0be6ac073b3937c))
* **virtual_motor:** Capture the plant at full rate and run disturbance profiles ([#694](https://github.com/embedded-pro/e-foc/issues/694)) ([7c41eba](https://github.com/embedded-pro/e-foc/commit/7c41ebad77f95114d7d95b52b3dfbfd1ed95ded1))
* **virtual_motor:** Give each virtual motor a fixed current-sense offset per phase ([#698](https://github.com/embedded-pro/e-foc/issues/698)) ([f66a80f](https://github.com/embedded-pro/e-foc/commit/f66a80fa333e26f63ecddb46c98ef920088f736b))
* **virtual_motor:** Issue log, Help menu and About, and eight motors per bus ([#706](https://github.com/embedded-pro/e-foc/issues/706)) ([ccb0dce](https://github.com/embedded-pro/e-foc/commit/ccb0dce3e25d83402d29092bdee480518e734583))
* **virtual_motor:** Plant port for pause, step and live torque and noise ([#691](https://github.com/embedded-pro/e-foc/issues/691)) ([be58302](https://github.com/embedded-pro/e-foc/commit/be58302aec572b443270f02865fab774e9c5741d))
* **virtual_motor:** Run the application as a virtual motor on a virtual CAN bus ([#690](https://github.com/embedded-pro/e-foc/issues/690)) ([95ea1f3](https://github.com/embedded-pro/e-foc/commit/95ea1f322785173a29098259f69fbc560672b2c3))
* **virtual_motor:** Ship the Virtual Motor app and its virtual motor program in the Debian package ([#702](https://github.com/embedded-pro/e-foc/issues/702)) ([31a3ff1](https://github.com/embedded-pro/e-foc/commit/31a3ff12a02845a11e733f72cc8d37a1636f0bfe))
* **virtual_motor:** Ship the Virtual Motor app and its virtual motor program in the Windows installer ([#704](https://github.com/embedded-pro/e-foc/issues/704)) ([a4467cd](https://github.com/embedded-pro/e-foc/commit/a4467cd3af4b997d05e97dd6e3e0952820fb35d4))
* **virtual_motor:** Show a virtual motor's plant on scopes with triggered captures ([#696](https://github.com/embedded-pro/e-foc/issues/696)) ([3b260e3](https://github.com/embedded-pro/e-foc/commit/3b260e3f0eb44a047a45601064392166aa61fb9c))
* **virtual_motor:** Show the modulation hexagon, the turning rotor and the encoder's error ([#697](https://github.com/embedded-pro/e-foc/issues/697)) ([6916f68](https://github.com/embedded-pro/e-foc/commit/6916f6876ec68a70fc24a5cc8ec09f3319fe49b8))
* **virtual_motor:** Start a virtual motor calibrated for its plant ([#708](https://github.com/embedded-pro/e-foc/issues/708)) ([e016a87](https://github.com/embedded-pro/e-foc/commit/e016a877392cf9a2e1ddd58c66a07d319d4955c0))
* **virtual_motor:** Stream the plant's signals through the plant port ([#693](https://github.com/embedded-pro/e-foc/issues/693)) ([d5904b6](https://github.com/embedded-pro/e-foc/commit/d5904b64f6ff51159b1717658973ef4cc0cfa731))
* **virtual_motor:** Write, load, save and run disturbance profiles from the motor window ([#701](https://github.com/embedded-pro/e-foc/issues/701)) ([27755a4](https://github.com/embedded-pro/e-foc/commit/27755a4358d2f76adbc5296915a809d323245bf9))


### Performance Improvements

* **foc:** Cheaper calibration observers and a constructor-injected current stream ([#712](https://github.com/embedded-pro/e-foc/issues/712)) ([6f22aaf](https://github.com/embedded-pro/e-foc/commit/6f22aaf072235556e0375e03b222ecb79a563ecf))
* Pick up the shorter ADC and PWM interrupt paths of the HALs ([#709](https://github.com/embedded-pro/e-foc/issues/709)) ([47479ec](https://github.com/embedded-pro/e-foc/commit/47479ec32fccbf7c8e85656d3dbf708379d16cda))


### Documentation

* State the single-turn position limit in REQ-CTL-003 ([#687](https://github.com/embedded-pro/e-foc/issues/687)) ([49509c2](https://github.com/embedded-pro/e-foc/commit/49509c29f2dffbae46a5f12996eb7dc7a3e75469)), closes [#497](https://github.com/embedded-pro/e-foc/issues/497)


### Build System

* **cmake:** Use EmIL and toolbox compiler helpers, mark dependencies SYSTEM ([#658](https://github.com/embedded-pro/e-foc/issues/658)) ([2f28fb2](https://github.com/embedded-pro/e-foc/commit/2f28fb24f81be974202908b95efaee7bfd94dfd6))
* **deps:** Bump gabrielfrasantos/embedded-devcontainer-cpp ([#707](https://github.com/embedded-pro/e-foc/issues/707)) ([347593c](https://github.com/embedded-pro/e-foc/commit/347593c1e374bebd805f210e9c626c0255a7b752))
* **deps:** Bump infra/hal/st from `598c730` to `b3c02f1` ([#668](https://github.com/embedded-pro/e-foc/issues/668)) ([74270e0](https://github.com/embedded-pro/e-foc/commit/74270e01be3a21a4eae060142724dfc2fd02543d))
* **deps:** Bump infra/hal/ti from `20c4592` to `f6d17e4` ([#667](https://github.com/embedded-pro/e-foc/issues/667)) ([7deceb7](https://github.com/embedded-pro/e-foc/commit/7deceb7eaa102ac52022fffa8cf33967fda822ae))
* **deps:** Bump the patch-minor-action-updates group with 3 updates ([#669](https://github.com/embedded-pro/e-foc/issues/669)) ([c6cf87f](https://github.com/embedded-pro/e-foc/commit/c6cf87ff2e36ec2491e48d2de1e595d254674c38))
* Fit the embedded Debug image in the TM4C129 application slot ([#716](https://github.com/embedded-pro/e-foc/issues/716)) ([3c6d974](https://github.com/embedded-pro/e-foc/commit/3c6d974c619f715e23177ad131d484eb83411cec))
* **tools:** Remove the desktop simulator in favour of virtual motors ([#685](https://github.com/embedded-pro/e-foc/issues/685)) ([a622458](https://github.com/embedded-pro/e-foc/commit/a6224580f3d5653d53316d0ab65b42f92a4f6c09))


### Continuous Integration

* Gate the cycle budget on the worst path ([#692](https://github.com/embedded-pro/e-foc/issues/692)) ([4db414b](https://github.com/embedded-pro/e-foc/commit/4db414bb484090fd2e037d982bd1a93fb0c23110))
* Give each loop of the estimators its own bound in the cycle gate ([#710](https://github.com/embedded-pro/e-foc/issues/710)) ([d9803a2](https://github.com/embedded-pro/e-foc/commit/d9803a23c2009f7063a73789bbc29ce05d8b1634))
* Use ccache in every compiling job and the native tool sub-build ([#700](https://github.com/embedded-pro/e-foc/issues/700)) ([3811889](https://github.com/embedded-pro/e-foc/commit/381188995a195a10a05e65f2390273ac11f964db))


### Code Refactoring

* **nvm:** One record path, no unused operations or fields ([#660](https://github.com/embedded-pro/e-foc/issues/660)) ([b61aa97](https://github.com/embedded-pro/e-foc/commit/b61aa97123cf9258e29939d79f79d68c1830f30b))

## [2.0.1](https://github.com/embedded-pro/e-foc/compare/v2.0.0...v2.0.1) (2026-11-07)


### Bug Fixes

* **can-commander:** Connect slcan adapters whose firmware never acknowledges commands ([#648](https://github.com/embedded-pro/e-foc/issues/648)) ([bdd666d](https://github.com/embedded-pro/e-foc/commit/bdd666da86fed264ced651513e6aeafd1626eeaf))
* **sil:** Stage the NVM image only once the scenario's first emulator is stopped ([#649](https://github.com/embedded-pro/e-foc/issues/649)) ([98911b7](https://github.com/embedded-pro/e-foc/commit/98911b71fa695a9001e17def3ea74015914395c6))


### Continuous Integration

* Build release and requirements documents in the documentation container ([#646](https://github.com/embedded-pro/e-foc/issues/646)) ([5f90e8b](https://github.com/embedded-pro/e-foc/commit/5f90e8ba330c828137fc24c497bc03259bb0e18a))
* Build the booklet in the embedded-devcontainer-documentation container ([#644](https://github.com/embedded-pro/e-foc/issues/644)) ([c09447d](https://github.com/embedded-pro/e-foc/commit/c09447dd19159f1c29b0ca5c5599e9d3d1175fc2))

## [2.0.0](https://github.com/embedded-pro/e-foc/compare/v1.6.0...v2.0.0) (2026-11-06)


### ⚠ BREAKING CHANGES

* **state-machine:** an EK-TM4C1294XL running a bootloader built for the 256 KB layout cannot take this firmware over CAN. Program it once with a debugger, bootloader and application together. EK-TM4C123GXL firmware is no longer built or released.
* **supervision:** an EK-TM4C1294XL running a bootloader built for the 256 KB layout cannot take this firmware over CAN. Program it once with a debugger, bootloader and application together. EK-TM4C123GXL firmware is no longer built or released.
* **bootloader:** an EK-TM4C1294XL running a bootloader built for the 256 KB layout cannot take this firmware over CAN. Program it once with a debugger, bootloader and application together. EK-TM4C123GXL firmware is no longer built or released.

### Features

* **bootloader:** 320 KB application and staging slots; drop the EK-TM4C123GXL ([#607](https://github.com/embedded-pro/e-foc/issues/607)) ([10e5529](https://github.com/embedded-pro/e-foc/commit/10e552918185ec31d75f6e69723a944580c650b5))
* **bootloader:** Application header, image descriptor and the start check ([#523](https://github.com/embedded-pro/e-foc/issues/523)) ([baca131](https://github.com/embedded-pro/e-foc/commit/baca1310c6fc2a1a70ce335472c868c08b2a5f30))
* **bootloader:** EK-TM4C1294XL application behind the bootloader ([#526](https://github.com/embedded-pro/e-foc/issues/526)) ([cfae276](https://github.com/embedded-pro/e-foc/commit/cfae27699d3c0677fab518d2dbe678c76089fa8c))
* **bootloader:** EK-TM4C1294XL flash layout and the bootloader ([#525](https://github.com/embedded-pro/e-foc/issues/525)) ([9f6033d](https://github.com/embedded-pro/e-foc/commit/9f6033df75386d8c6fcd2f9e5810347dbcc8ff85))
* **bootloader:** Run at the application's clock on the EK-TM4C1294XL ([#620](https://github.com/embedded-pro/e-foc/issues/620)) ([705bc30](https://github.com/embedded-pro/e-foc/commit/705bc307f17471f3240704557beff3dc7d73c12d))
* **bootloader:** Status journal ([#522](https://github.com/embedded-pro/e-foc/issues/522)) ([d5b3200](https://github.com/embedded-pro/e-foc/commit/d5b320040d10080024734d64469e766c103e135b))
* **can-commander:** Download a firmware pack to a motor controller ([#576](https://github.com/embedded-pro/e-foc/issues/576)) ([74d741c](https://github.com/embedded-pro/e-foc/commit/74d741c46208dd6f6f915a1901431da88e8e14bb))
* **can-commander:** Firmware identity and pack inspection ([#575](https://github.com/embedded-pro/e-foc/issues/575)) ([652b7f6](https://github.com/embedded-pro/e-foc/commit/652b7f6102c1c3d34433c32c29323980a2cabb02))
* **can-commander:** Firmware tab ([#578](https://github.com/embedded-pro/e-foc/issues/578)) ([ca73964](https://github.com/embedded-pro/e-foc/commit/ca739642c27c3748f85b8d56347a61d232c5844c))
* **can-commander:** Resume a stalled download, apply a staged pack and find the release's pack ([#577](https://github.com/embedded-pro/e-foc/issues/577)) ([2ec1e0f](https://github.com/embedded-pro/e-foc/commit/2ec1e0fdfc9ea6cb54fe94a1c0ad490c26eeec50))
* **can-commander:** Show and clear the controller's fault history ([#633](https://github.com/embedded-pro/e-foc/issues/633)) ([3cad446](https://github.com/embedded-pro/e-foc/commit/3cad446c2845be60ecc1f144f95c2d69f0a2c2a3))
* **can:** Report firmware version and board kind, and print the build's version in the banner ([#536](https://github.com/embedded-pro/e-foc/issues/536)) ([fca7c8f](https://github.com/embedded-pro/e-foc/commit/fca7c8f2744d4e0694c6f28a8851aab8b5dbe06e))
* **can:** Wire the firmware-upgrade service beside the FOC motor category ([#572](https://github.com/embedded-pro/e-foc/issues/572)) ([b9e61f9](https://github.com/embedded-pro/e-foc/commit/b9e61f967f714d14255549763f53165b2dde13a0))
* **firmware-upgrade:** Apply a staged pack, on the board's staging flash and status journal ([#571](https://github.com/embedded-pro/e-foc/issues/571)) ([87e7429](https://github.com/embedded-pro/e-foc/commit/87e74290725e6a5f0b79d785200e6f1806a3a09e))
* **firmware-upgrade:** Check an upgrade pack's header ([#569](https://github.com/embedded-pro/e-foc/issues/569)) ([952b23e](https://github.com/embedded-pro/e-foc/commit/952b23e2a45ea918f95d9d41330b7ae86e1796fd))
* **firmware-upgrade:** Download and stage an upgrade pack ([#570](https://github.com/embedded-pro/e-foc/issues/570)) ([9fe653a](https://github.com/embedded-pro/e-foc/commit/9fe653a5be0512fe88415afdadf7df05c797ae03))
* **foc:** Keep position travel within software position limits ([#615](https://github.com/embedded-pro/e-foc/issues/615)) ([a1919c1](https://github.com/embedded-pro/e-foc/commit/a1919c1c6c2e9e528d0263bb7f408e4e50112b61))
* **foc:** Let the duties follow a measured bus voltage ([#610](https://github.com/embedded-pro/e-foc/issues/610)) ([6bb3a3d](https://github.com/embedded-pro/e-foc/commit/6bb3a3dfea2cd2d0e809049f4bacce67e00ea53b))
* **services:** Keep the last eight faults across power cycles and read them over CAN ([#632](https://github.com/embedded-pro/e-foc/issues/632)) ([4f23368](https://github.com/embedded-pro/e-foc/commit/4f23368649c9868d7144de0c263dde6267500913))
* **services:** Measure the bus every 10 ms so the duties follow it ([#612](https://github.com/embedded-pro/e-foc/issues/612)) ([f62f921](https://github.com/embedded-pro/e-foc/commit/f62f92178a8fe5ec2af7771103335a70b234fbba))
* **state-machine:** Re-measure the current offsets at the first Enable ([#609](https://github.com/embedded-pro/e-foc/issues/609)) ([2f93dd7](https://github.com/embedded-pro/e-foc/commit/2f93dd76f8b1c769c95eebc475b91b72e17b94a7))
* **state-machine:** Recalibrate the loops from settled online estimates while stopped ([#637](https://github.com/embedded-pro/e-foc/issues/637)) ([4f021f4](https://github.com/embedded-pro/e-foc/commit/4f021f4e86f207436df1bd7e77a73f2398d3c673))
* **state-machine:** Start from a stored encoder index angle instead of re-aligning ([#643](https://github.com/embedded-pro/e-foc/issues/643)) ([bbb36b4](https://github.com/embedded-pro/e-foc/commit/bbb36b46d618a1a0f7e8568d0164bd874e861bc6))
* **state-machine:** Store the recalibrated inductance, inertia and friction ([#638](https://github.com/embedded-pro/e-foc/issues/638)) ([6b02a0e](https://github.com/embedded-pro/e-foc/commit/6b02a0e1bc923de513d22e9cc38573d602d94ea8))
* **supervision:** Derate the current near the temperature limit and trip at it ([#621](https://github.com/embedded-pro/e-foc/issues/621)) ([53c2cf7](https://github.com/embedded-pro/e-foc/commit/53c2cf7f5136e3f32409ad227801aee82d09a9ae))
* **supervision:** Detect a frozen encoder in every mode, and refuse an alignment the encoder does not follow ([#518](https://github.com/embedded-pro/e-foc/issues/518)) ([df89c14](https://github.com/embedded-pro/e-foc/commit/df89c14032261c94a6ea22285a0aca672c42ff23))
* **supervision:** Drive limits, motor overload protection and torque-mode cogging compensation ([#608](https://github.com/embedded-pro/e-foc/issues/608)) ([be8aacf](https://github.com/embedded-pro/e-foc/commit/be8aacfb2041bdcf44088d07457f2714b001b98e))
* **supervision:** Fault a rotor carried past the software position limits ([#616](https://github.com/embedded-pro/e-foc/issues/616)) ([0717f22](https://github.com/embedded-pro/e-foc/commit/0717f2281de46ad9d27d1dc4399c5f2dd3db03e6))
* **supervision:** Fault a running drive whose bus leaves the operator's voltage limits ([#622](https://github.com/embedded-pro/e-foc/issues/622)) ([00409a7](https://github.com/embedded-pro/e-foc/commit/00409a7d40e101395a68ee6147a2042e9b7df1f6))
* **supervision:** Infer the winding temperature from the online resistance ([#618](https://github.com/embedded-pro/e-foc/issues/618)) ([e94e628](https://github.com/embedded-pro/e-foc/commit/e94e628f4427314be640f6c09c472b5f66f5ec5f))
* **supervision:** Report a disconnected motor or an open phase as a missing phase ([#517](https://github.com/embedded-pro/e-foc/issues/517)) ([e2ef4cf](https://github.com/embedded-pro/e-foc/commit/e2ef4cfe042e75b92b1440df44afa6c9431ddc05))
* **supervision:** Report the target reached in position mode ([#614](https://github.com/embedded-pro/e-foc/issues/614)) ([30004df](https://github.com/embedded-pro/e-foc/commit/30004dfe55bfb26d6cfa9f0f24431e1555788b7d))


### Bug Fixes

* **bootloader:** Keep the staging slot and the journal in the upper flash half ([#623](https://github.com/embedded-pro/e-foc/issues/623)) ([30d1556](https://github.com/embedded-pro/e-foc/commit/30d15561537d19de34d168662f31b8149dbc22c8))
* **can-commander:** An emergency stop ends the motor's firmware download ([#592](https://github.com/embedded-pro/e-foc/issues/592)) ([27edb84](https://github.com/embedded-pro/e-foc/commit/27edb84a0c1ac18f2f744144822c3c68a40cb43d))
* **can-commander:** Name the step a firmware refusal answers ([#590](https://github.com/embedded-pro/e-foc/issues/590)) ([46f66ae](https://github.com/embedded-pro/e-foc/commit/46f66aec5cd386f0761bbf4d8c34653480aa162d))
* **can-commander:** Say what goes on when a transfer is abandoned during an apply ([#594](https://github.com/embedded-pro/e-foc/issues/594)) ([f411964](https://github.com/embedded-pro/e-foc/commit/f41196439c53b6e80f1ee8f8ba5326e14f39c8c8))
* **can-commander:** Send a block or Verify again when the controller answers Busy ([#591](https://github.com/embedded-pro/e-foc/issues/591)) ([753e4c6](https://github.com/embedded-pro/e-foc/commit/753e4c64321199bb6e5f5342b4a6894598e8c41d))
* **can-commander:** Show the firmware step in the status line while the bar is busy ([#595](https://github.com/embedded-pro/e-foc/issues/595)) ([6121f8e](https://github.com/embedded-pro/e-foc/commit/6121f8e16edf8f42be169433685d6e1d2d900d3e))
* **can-commander:** Try Again asks the download's confirmation, after a failed download only ([#593](https://github.com/embedded-pro/e-foc/issues/593)) ([9daa4ed](https://github.com/embedded-pro/e-foc/commit/9daa4ed785478bc826d2d48a5c05704923fb2de1))
* **can:** Report every fault code and Ready distinctly (contract 2.8) ([#541](https://github.com/embedded-pro/e-foc/issues/541)) ([ae52acb](https://github.com/embedded-pro/e-foc/commit/ae52acb74975980336964f2c1ef75d2fb946f417))
* **foc:** The PID position law no longer drops the part of a step its clamp holds back ([#617](https://github.com/embedded-pro/e-foc/issues/617)) ([07881b8](https://github.com/embedded-pro/e-foc/commit/07881b8415b22e2698024c7c7a8ad897c29f2c74))
* **platform:** Count a control interrupt requested again before it returns ([#542](https://github.com/embedded-pro/e-foc/issues/542)) ([bb74c38](https://github.com/embedded-pro/e-foc/commit/bb74c38450ffbca3e2b00d0c3c1dbd9642b350a6))
* **platform:** Rebuild a hidden low-side shunt phase so its offset comes out right ([#539](https://github.com/embedded-pro/e-foc/issues/539)) ([dcbbba5](https://github.com/embedded-pro/e-foc/commit/dcbbba5e4f3510eaa864b381f246f5a6731196e7))
* **platform:** Report a real board protection status on TI and ST ([#535](https://github.com/embedded-pro/e-foc/issues/535)) ([40a6e81](https://github.com/embedded-pro/e-foc/commit/40a6e81004760ec75bb66dee1724a8b9522dc840))
* **qemu:** The emulated flash files are written in place and a failed call stops the firmware ([#603](https://github.com/embedded-pro/e-foc/issues/603)) ([7fc083e](https://github.com/embedded-pro/e-foc/commit/7fc083ea2d4a487c3115711109753bcb54bc2d3b))
* **services:** Hold the online R and L while the current does not follow its reference ([#634](https://github.com/embedded-pro/e-foc/issues/634)) ([ffd0f9f](https://github.com/embedded-pro/e-foc/commit/ffd0f9fd70d5b3a1200f42539160a5e00da31fa7))
* **services:** Identify resistance and inductance with the live bus voltage ([#613](https://github.com/embedded-pro/e-foc/issues/613)) ([7b94902](https://github.com/embedded-pro/e-foc/commit/7b94902e28c8e3d95d25f3fdff5371106f829588))
* **state_machine:** Raise the calibrated speed-loop bandwidth to 100 rad/s ([#550](https://github.com/embedded-pro/e-foc/issues/550)) ([3b2f617](https://github.com/embedded-pro/e-foc/commit/3b2f6171b08640a7e0c2cdf7d3095af675769566)), closes [#467](https://github.com/embedded-pro/e-foc/issues/467)


### Performance Improvements

* **platform:** Take EmIL's inline interrupt and cycle-count reads ([#555](https://github.com/embedded-pro/e-foc/issues/555)) ([e53b7bb](https://github.com/embedded-pro/e-foc/commit/e53b7bbdac62d5e4adc420f530af6dcf1ff9a940))


### Documentation

* **bootloader:** Record the install and boot times at the application's clock ([#626](https://github.com/embedded-pro/e-foc/issues/626)) ([fbb9c53](https://github.com/embedded-pro/e-foc/commit/fbb9c53cae061ab1854792f4ef6f4921770bda78))
* **bootloader:** The hardware_test image replaces the bootloader ([#582](https://github.com/embedded-pro/e-foc/issues/582)) ([6a5aa16](https://github.com/embedded-pro/e-foc/commit/6a5aa162aaf02bf03b5d6f455c299b686cdf6807))
* **bootloader:** The ST boards have no bootloader yet ([#581](https://github.com/embedded-pro/e-foc/issues/581)) ([a962fe6](https://github.com/embedded-pro/e-foc/commit/a962fe6208de31fdc3aa47e38e3878b772a15271))
* **can-commander:** The SHA-256 is the digest GitHub records for the asset ([#583](https://github.com/embedded-pro/e-foc/issues/583)) ([1871c61](https://github.com/embedded-pro/e-foc/commit/1871c61c9ceb4d3b8cf30be40ba70e7b64641cae))
* Design the bootloader and firmware update over CAN ([#519](https://github.com/embedded-pro/e-foc/issues/519)) ([fb30697](https://github.com/embedded-pro/e-foc/commit/fb3069758c79371568b0d6cf703838192af5fff8))
* **error-handling:** Record why the board trip paths have no automated test ([#556](https://github.com/embedded-pro/e-foc/issues/556)) ([646265e](https://github.com/embedded-pro/e-foc/commit/646265efcb4c7d60f7d078f981411046b8ef9c26)), closes [#487](https://github.com/embedded-pro/e-foc/issues/487)
* **firmware-upgrade:** The apply scenario starts from a staged pack ([#586](https://github.com/embedded-pro/e-foc/issues/586)) ([79f9323](https://github.com/embedded-pro/e-foc/commit/79f93234282a3921a2161852246bb2119cb32166))
* **firmware-upgrade:** The read-back of erased sectors and programmed pages ([#584](https://github.com/embedded-pro/e-foc/issues/584)) ([9eab3e3](https://github.com/embedded-pro/e-foc/commit/9eab3e3f229f4cc2196e08107b287e3cde1cbc0b))
* **power-stage:** Record why sub-dead-band pulses at the bottom are left unhandled ([#537](https://github.com/embedded-pro/e-foc/issues/537)) ([3af9862](https://github.com/embedded-pro/e-foc/commit/3af98628a2ab0cc8e5e9a4670f0542f27c71f82d))
* **requirements:** Split product requirements from acceptance criteria ([#642](https://github.com/embedded-pro/e-foc/issues/642)) ([a3982cb](https://github.com/embedded-pro/e-foc/commit/a3982cb01cfd6eeec78c6eeac0a810d0cb9a4021))
* **requirements:** Status and verification for the bootloader requirements ([#585](https://github.com/embedded-pro/e-foc/issues/585)) ([6963d29](https://github.com/embedded-pro/e-foc/commit/6963d29975397018c7d26e72f87eb64c6e00f4f8))
* **requirements:** Trace requirements to scenarios, fix contradictions, quantify criteria ([#533](https://github.com/embedded-pro/e-foc/issues/533)) ([cf14ea6](https://github.com/embedded-pro/e-foc/commit/cf14ea6fc7e4dbdc317790f1eb1367b6f06e07a4))
* **watchdog:** Record the unsupervised control interrupt as an accepted risk ([#531](https://github.com/embedded-pro/e-foc/issues/531)) ([213ddb9](https://github.com/embedded-pro/e-foc/commit/213ddb9dd0a666e2ecf065863206ef6c12b57567))


### Build System

* **bootloader:** Reserve the bootloader's stack and check it at the link ([#601](https://github.com/embedded-pro/e-foc/issues/601)) ([9b858ae](https://github.com/embedded-pro/e-foc/commit/9b858aea2b884f3b509f1a2c8b2a409fa1a50521))
* **bootloader:** The pack script refuses a value that does not fit its field ([#587](https://github.com/embedded-pro/e-foc/issues/587)) ([aad5e30](https://github.com/embedded-pro/e-foc/commit/aad5e305b558636db4a14f3cb0fcbe7302638e3e))
* Bring can-lite with one pending heartbeat and priority admission to the send queue ([#628](https://github.com/embedded-pro/e-foc/issues/628)) ([6ec1a43](https://github.com/embedded-pro/e-foc/commit/6ec1a435352ba57beebeb04c4c78a5e30e1d0f26))
* **deps:** Can-lite 1.0.0 and the submodules the bootloader needs ([#521](https://github.com/embedded-pro/e-foc/issues/521)) ([dbbaea6](https://github.com/embedded-pro/e-foc/commit/dbbaea601c51ca47b9cbc94989d8282c165730f5))
* One generated version header ([#599](https://github.com/embedded-pro/e-foc/issues/599)) ([b579104](https://github.com/embedded-pro/e-foc/commit/b5791047cf8f4e4304015ea3c24bf980a774c60f))


### Continuous Integration

* **release:** Publish the signed upgrade pack of each board with a bootloader ([#574](https://github.com/embedded-pro/e-foc/issues/574)) ([cc4f1ad](https://github.com/embedded-pro/e-foc/commit/cc4f1ad326dc14ff79505a7f7a122c3110277886))

## [1.6.0](https://github.com/embedded-pro/e-foc/compare/v1.5.0...v1.6.0) (2026-10-30)


### Features

* **can:** Stream window-mean Id, Iq and rotor position at the telemetry rate ([#515](https://github.com/embedded-pro/e-foc/issues/515)) ([7800f64](https://github.com/embedded-pro/e-foc/commit/7800f64146ff5f604ab807c05dfc83ba524f4407))
* **supervision:** Report a held rotor as a stall, configurable over CAN ([#514](https://github.com/embedded-pro/e-foc/issues/514)) ([8514ba7](https://github.com/embedded-pro/e-foc/commit/8514ba70db4f4a2139dfeac3bc8569b89321b3b4))
* **targets:** Replace STM32F407G-DISC1 with a NUCLEO-G474RE that drives E-FOC-HARDWARE ([#509](https://github.com/embedded-pro/e-foc/issues/509)) ([059d138](https://github.com/embedded-pro/e-foc/commit/059d13842ad531ec2f80ba3bbec3932dcb898327))


### Bug Fixes

* Report position within half a turn of the alignment zero, and a one-turn position knob ([#513](https://github.com/embedded-pro/e-foc/issues/513)) ([87ee897](https://github.com/embedded-pro/e-foc/commit/87ee8974c13cc36f7e77cf7d37132b9a8b2daae7))


### Performance Improvements

* **targets:** Drop FaultTracer from ST images, pool TI GPIO interrupts, TM4C123 budget banners ([#512](https://github.com/embedded-pro/e-foc/issues/512)) ([ff4551e](https://github.com/embedded-pro/e-foc/commit/ff4551e6747a4dece070f4f103976fd1d3c33519))


### Continuous Integration

* One cycle banner per MCU, and cycle and memory budgets for NUCLEO-G474RE ([#511](https://github.com/embedded-pro/e-foc/issues/511)) ([6fd94e1](https://github.com/embedded-pro/e-foc/commit/6fd94e1481233e94df87bf76d81c4231a3071f7b))

## [1.5.0](https://github.com/embedded-pro/e-foc/compare/v1.4.0...v1.5.0) (2026-10-29)


### Features

* **calibration:** Identify the flux linkage after alignment, before the mechanical step ([#454](https://github.com/embedded-pro/e-foc/issues/454)) ([85df3c0](https://github.com/embedded-pro/e-foc/commit/85df3c02694394fe1aa9c80fe92a96ea2e529fa2))
* **foc:** A q-axis current command in every cascade, with its applied voltage ([#455](https://github.com/embedded-pro/e-foc/issues/455)) ([fe4aad8](https://github.com/embedded-pro/e-foc/commit/fe4aad885a26eeaff4e739650e7c9fe009f3d291))
* **foc:** Bound the automatic current-loop bandwidth by the measured sensor noise ([#451](https://github.com/embedded-pro/e-foc/issues/451)) ([a4605fe](https://github.com/embedded-pro/e-foc/commit/a4605fe8df99ffff91a67c3ecd7518adc483c409))
* **services:** Confirm the current offsets with a second measurement ([#460](https://github.com/embedded-pro/e-foc/issues/460)) ([ee6472d](https://github.com/embedded-pro/e-foc/commit/ee6472d3cf7a36cd3b6092068018c0b51907233c))
* **services:** Identify the flux linkage from the back-EMF while the rotor coasts ([#456](https://github.com/embedded-pro/e-foc/issues/456)) ([a5ea0c6](https://github.com/embedded-pro/e-foc/commit/a5ea0c673dc4c47f5b97109df1052c0f1ce56165))


### Bug Fixes

* **adc:** Make a short ADC read a failure in the TI driver, and make that failure cut the bridge ([#443](https://github.com/embedded-pro/e-foc/issues/443)) ([4af3259](https://github.com/embedded-pro/e-foc/commit/4af32598672272886da185afbd49b321ebda32ab))
* **can_commander:** Show the current bandwidth for deadbeat and name the flux-linkage step ([#458](https://github.com/embedded-pro/e-foc/issues/458)) ([bf85d6c](https://github.com/embedded-pro/e-foc/commit/bf85d6c22e19eb1268005c1578f64607b50e4c6a))
* **can:** Measure the current-sensor offsets in an electrical identification over CAN ([#448](https://github.com/embedded-pro/e-foc/issues/448)) ([0e59279](https://github.com/embedded-pro/e-foc/commit/0e59279cf3cfd4c968897f8c143a645cab1a9f00))
* **foc:** Deadbeat predicts the late duty and removes the voltage error its model misses ([#449](https://github.com/embedded-pro/e-foc/issues/449)) ([7c4f71e](https://github.com/embedded-pro/e-foc/commit/7c4f71ea0857f4393398d64e754b5f0866370ed7))
* **integration-tests:** Print why the target setup failed before the run aborts ([#452](https://github.com/embedded-pro/e-foc/issues/452)) ([0f8e574](https://github.com/embedded-pro/e-foc/commit/0f8e57446611c8b315f91caac1f0bd72fc769606))
* **platform:** Decimate phase currents in one shared adapter, not in each platform ([#453](https://github.com/embedded-pro/e-foc/issues/453)) ([3fd3347](https://github.com/embedded-pro/e-foc/commit/3fd33472e1e8accd928aa90fb7a302b8ba9db528))
* **services:** Release the flux-linkage spin-up ahead of a fast rotor ([#459](https://github.com/embedded-pro/e-foc/issues/459)) ([b9a9f08](https://github.com/embedded-pro/e-foc/commit/b9a9f08a6f931c0622d78243cd3a3cae51fd38d7))
* Take the hal-ti change that drops a misaligned ADC batch instead of aborting ([#447](https://github.com/embedded-pro/e-foc/issues/447)) ([eac48c4](https://github.com/embedded-pro/e-foc/commit/eac48c425cdb2ead2d8be2199f0b30518526bb37))


### Performance Improvements

* **foc:** Keep only the open check of the q-axis voltage window inline ([#457](https://github.com/embedded-pro/e-foc/issues/457)) ([ae8cac1](https://github.com/embedded-pro/e-foc/commit/ae8cac11490d84facf52316d7c50efe30fec105d))
* Take the hal-ti PWM and EMIL HotSwapFunction speed-ups ([#446](https://github.com/embedded-pro/e-foc/issues/446)) ([33b6ee3](https://github.com/embedded-pro/e-foc/commit/33b6ee3cf6e462b7ed57bdb3b2c85e9d162441f3))
* Trim per-tick work from the 20 kHz path ([#440](https://github.com/embedded-pro/e-foc/issues/440)) ([99feb79](https://github.com/embedded-pro/e-foc/commit/99feb791677d43560bbaadc188fff220e45b9703))


### Documentation

* **theory:** A reading path from motor physics to noise, a practical part, and animations ([#461](https://github.com/embedded-pro/e-foc/issues/461)) ([107d563](https://github.com/embedded-pro/e-foc/commit/107d5633caf07fc00d0af41115d472f681816dd7))
* Trim code comments to one line and document the rotor standstill service ([#438](https://github.com/embedded-pro/e-foc/issues/438)) ([20003bf](https://github.com/embedded-pro/e-foc/commit/20003bfe1e968f50e812ec6fbda3c14547e20214))

## [1.4.0](https://github.com/embedded-pro/e-foc/compare/v1.3.0...v1.4.0) (2026-10-27)


### Features

* Keep the rotor aligned across mode switches; setpoint knobs and refused-command advice in the CAN Commander ([#434](https://github.com/embedded-pro/e-foc/issues/434)) ([96e3cb1](https://github.com/embedded-pro/e-foc/commit/96e3cb1aa84c0c2bfe0b33195dbdb2834280d325))

## [1.3.0](https://github.com/embedded-pro/e-foc/compare/v1.2.1...v1.3.0) (2026-10-26)


### Features

* **can:** Choose controllers per mode and set every setting and motor parameter over CAN (contract 2.1) ([#429](https://github.com/embedded-pro/e-foc/issues/429)) ([5f2fca4](https://github.com/embedded-pro/e-foc/commit/5f2fca42859dc650c24cdd35977a781d11c316e1))
* **can:** Contract 2.2 and CAN-only SIL/HIL ([#430](https://github.com/embedded-pro/e-foc/issues/430)) ([0884e8c](https://github.com/embedded-pro/e-foc/commit/0884e8c0b21b1c1924b43ffcda475e322ac20fe9))

## [1.2.1](https://github.com/embedded-pro/e-foc/compare/v1.2.0...v1.2.1) (2026-10-24)


### Bug Fixes

* **can_commander:** Build the Windows tools with MSVC again ([adcf477](https://github.com/embedded-pro/e-foc/commit/adcf477e101908ba2e7a9f41b5d2039a9d951467))


### Continuous Integration

* Build the Linux and Windows tools the same way in CI and in the release ([adcf477](https://github.com/embedded-pro/e-foc/commit/adcf477e101908ba2e7a9f41b5d2039a9d951467))

## [1.2.0](https://github.com/embedded-pro/e-foc/compare/v1.1.0...v1.2.0) (2026-10-24)


### Features

* **can_commander:** Install updates from inside the tool and restart ([#423](https://github.com/embedded-pro/e-foc/issues/423)) ([efe6db6](https://github.com/embedded-pro/e-foc/commit/efe6db6a45a3b4ad2111020d028924cbae945760))
* **can_commander:** Use can-lite's host drivers for slcan, candleLight, PCAN and Kvaser ([#425](https://github.com/embedded-pro/e-foc/issues/425)) ([c8b35c4](https://github.com/embedded-pro/e-foc/commit/c8b35c476fe7864fa7056d5e04678967791a889c))


### Continuous Integration

* **release:** Attest release provenance and sign Windows installers through SignPath ([#422](https://github.com/embedded-pro/e-foc/issues/422)) ([9cef04f](https://github.com/embedded-pro/e-foc/commit/9cef04fc58e75191be66fb3f9af8f8bbf1bce3b3))

## [1.1.0](https://github.com/embedded-pro/e-foc/compare/v1.0.0...v1.1.0) (2026-10-24)


### Features

* **can_commander:** Installers, multi-motor tabs, issue log and update check ([#418](https://github.com/embedded-pro/e-foc/issues/418)) ([5e12c28](https://github.com/embedded-pro/e-foc/commit/5e12c2895d670ff0a4dca889ba176f55b2923e52))
* **can:** Derive the CAN node ID from the board ID jumpers ([#421](https://github.com/embedded-pro/e-foc/issues/421)) ([648bf00](https://github.com/embedded-pro/e-foc/commit/648bf00a6d566b559e9f68eaf913ddbf0d65a6f7))


### Bug Fixes

* **can_commander:** Run the CAN protocol client's timers on the GUI thread; main created no timer service and the client aborted in its constructor ([5e12c28](https://github.com/embedded-pro/e-foc/commit/5e12c2895d670ff0a4dca889ba176f55b2923e52))


### Continuous Integration

* **release:** Bundle documentation PDFs into one zip ([#420](https://github.com/embedded-pro/e-foc/issues/420)) ([4cc1b7b](https://github.com/embedded-pro/e-foc/commit/4cc1b7ba2e8ccc0436f6f6c67af220db6c774c2f))

## [1.0.0](https://github.com/embedded-pro/e-foc/compare/v0.0.1...v1.0.0) (2026-10-23)


### ⚠ BREAKING CHANGES

* FOC motor CAN contract major version is now 2; the MechanicalParamsResponse (0x87) layout changed.
* **platform:** PlatformFactory no longer provides Watchdog() or ResetFromWatchdogExpiry(), and control-loop progress no longer gates the watchdog. The hardware_test "watchdog <ms>" command is removed.
* **state_machine:** validate the lifecycle table at compile time against declared rules ([#325](https://github.com/embedded-pro/e-foc/issues/325))
* raw kp/ki/kd are no longer accepted anywhere in the FOC API; loops are tuned by closed-loop bandwidth in rad/s.

### Features

* Add can bus protocol ([#92](https://github.com/embedded-pro/e-foc/issues/92)) ([1530324](https://github.com/embedded-pro/e-foc/commit/1530324802946157a0d65dead76a81cea01eac57))
* Add dc motor ([81fd4ab](https://github.com/embedded-pro/e-foc/commit/81fd4ab4dcd98665a48f3fddcbf618ec2a24fba8))
* Add documentation for advanced control techniques ([#226](https://github.com/embedded-pro/e-foc/issues/226)) ([b8903cf](https://github.com/embedded-pro/e-foc/commit/b8903cf7a69a3f08670a0dfb8f097edb5171b45a))
* Add error handling implementation ([#137](https://github.com/embedded-pro/e-foc/issues/137)) ([581b351](https://github.com/embedded-pro/e-foc/commit/581b35192e83f3241f858b504e6ed5b4c7168233))
* Add foc state machine ([#127](https://github.com/embedded-pro/e-foc/issues/127)) ([b19b17c](https://github.com/embedded-pro/e-foc/commit/b19b17c641a357e7c1cb30c8b2c40ab96d129f8d))
* Add integration tests ([#129](https://github.com/embedded-pro/e-foc/issues/129)) ([7c8ed2c](https://github.com/embedded-pro/e-foc/commit/7c8ed2ccbf6ead4638bbec6ecdf8ff77696cb283))
* Add mechanical estimation ([#100](https://github.com/embedded-pro/e-foc/issues/100)) ([29f510d](https://github.com/embedded-pro/e-foc/commit/29f510d473adb85fed80a459548e71cfedb16bc8))
* Add new targets ([f6685f8](https://github.com/embedded-pro/e-foc/commit/f6685f8b44c5ae90ced1f0e1751e287be1ab35ab))
* Add nvm ([#119](https://github.com/embedded-pro/e-foc/issues/119)) ([e41fdf3](https://github.com/embedded-pro/e-foc/commit/e41fdf32719a91b688c97b93113271817be0691c))
* Add position controller ([#91](https://github.com/embedded-pro/e-foc/issues/91)) ([4db7d57](https://github.com/embedded-pro/e-foc/commit/4db7d57af346749f570cc42c94c38f7f66384431))
* Bldc implementation ([0ecbb85](https://github.com/embedded-pro/e-foc/commit/0ecbb855b80e2f252ed838b9a3cb127ac4c0cdfb))
* Board identity, named status LEDs, and power status ([#238](https://github.com/embedded-pro/e-foc/issues/238)) ([9c434c3](https://github.com/embedded-pro/e-foc/commit/9c434c31a84b2ef379532398f741589b3db3e21c))
* **calibration:** Measure the current sensors' offsets and remove them from every sample ([#390](https://github.com/embedded-pro/e-foc/issues/390)) ([0b16c1b](https://github.com/embedded-pro/e-foc/commit/0b16c1be0b3304a9df229a2c0a7711c4c309c78a))
* Foc layering ([#229](https://github.com/embedded-pro/e-foc/issues/229)) ([d35be43](https://github.com/embedded-pro/e-foc/commit/d35be4310b42219ace00c47dd4869e5dbee7c002))
* **foc:** Correct every duty for the bridge's dead-time loss ([#391](https://github.com/embedded-pro/e-foc/issues/391)) ([f6dde41](https://github.com/embedded-pro/e-foc/commit/f6dde413cd5c78ffb560c4991e81d062ad1570c3))
* **foc:** Measure the cogging torque at calibration and feed it forward ([#398](https://github.com/embedded-pro/e-foc/issues/398)) ([b6c46f4](https://github.com/embedded-pro/e-foc/commit/b6c46f44cb638d073ee90223a5398d0d861f71f2))
* **foc:** Read two low-side shunts and give the third phase's current from them ([#401](https://github.com/embedded-pro/e-foc/issues/401)) ([84dff48](https://github.com/embedded-pro/e-foc/commit/84dff48832b0d3dc2ff02b6eba421cf22003071f))
* Full refactor of foc ([#33](https://github.com/embedded-pro/e-foc/issues/33)) ([8292cd6](https://github.com/embedded-pro/e-foc/commit/8292cd632e5665a1773aa4c2739a005714785ca3))
* Hil layer  ([#155](https://github.com/embedded-pro/e-foc/issues/155)) ([7d3b655](https://github.com/embedded-pro/e-foc/commit/7d3b6555c3b68f15472b6a34731d326f6f015c9a))
* Implement CAN FOC service layer  ([#239](https://github.com/embedded-pro/e-foc/issues/239)) ([c29f690](https://github.com/embedded-pro/e-foc/commit/c29f6906775abb48f69a4e52288d816560d7bba8))
* Implement deferred stub commands in FocMotorCanBridge ([#241](https://github.com/embedded-pro/e-foc/issues/241)) ([9df8ff8](https://github.com/embedded-pro/e-foc/commit/9df8ff8a0f0f1e861ae708308fe012bc3c84ef1c))
* Improve hardware integration for tiva ([#168](https://github.com/embedded-pro/e-foc/issues/168)) ([7af5b76](https://github.com/embedded-pro/e-foc/commit/7af5b76038795b3bd971f282be98a26cd0def507))
* Motor parameter identification ([#71](https://github.com/embedded-pro/e-foc/issues/71)) ([e832736](https://github.com/embedded-pro/e-foc/commit/e83273669a868caff81365f81950618206d27e47))
* **platform:** Add a watchdog port and bump hal-ti to its WatchDog driver ([#303](https://github.com/embedded-pro/e-foc/issues/303)) ([56abcf4](https://github.com/embedded-pro/e-foc/commit/56abcf4b4c6a9238f2229d7a2ddfd8b88e310448))
* **platform:** Supervise the event dispatcher with the MCU watchdog ([#326](https://github.com/embedded-pro/e-foc/issues/326)) ([7dc0728](https://github.com/embedded-pro/e-foc/commit/7dc07286d19c110d50d557b26310369ec5edaf5b))
* Refactor classes in order to improve testability/readability ([91dac15](https://github.com/embedded-pro/e-foc/commit/91dac1562283a16887ca8627524db00ea5337495))
* Replace monolithic R/L estimator with dual-method services and Goertzel inductance injection ([#251](https://github.com/embedded-pro/e-foc/issues/251)) ([5cfd307](https://github.com/embedded-pro/e-foc/commit/5cfd3070f349164ae7dca473fec6fbaad03081f8))
* Run SIL from an emulator ([#249](https://github.com/embedded-pro/e-foc/issues/249)) ([3e44762](https://github.com/embedded-pro/e-foc/commit/3e447621621422af18f67ffb6459a88fb02de8da))
* **sil:** Make the motor plant an input and cover every control mode, controller and failure path ([#311](https://github.com/embedded-pro/e-foc/issues/311)) ([5626e7a](https://github.com/embedded-pro/e-foc/commit/5626e7a672190e454de83c0eb486799718f429ef))
* **sil:** Put a power stage with dead time between the duty and the winding ([#388](https://github.com/embedded-pro/e-foc/issues/388)) ([6b55509](https://github.com/embedded-pro/e-foc/commit/6b5550926d8d162f3a7731fda8f57508f7473a68))
* **sil:** Read the phase currents through the bench's shunts, amplifiers and converter ([#389](https://github.com/embedded-pro/e-foc/issues/389)) ([fa0d9e1](https://github.com/embedded-pro/e-foc/commit/fa0d9e160f24ad84f3cc4ec413329aec106ae71a))
* **sil:** Step response, disturbance rejection and parameter identification on two reference motors ([#318](https://github.com/embedded-pro/e-foc/issues/318)) ([84f178f](https://github.com/embedded-pro/e-foc/commit/84f178f1853c5ce69e107ad37118240830673e5b))
* **sil:** Time the control interrupt and fix the two overruns it finds ([#334](https://github.com/embedded-pro/e-foc/issues/334)) ([a25623a](https://github.com/embedded-pro/e-foc/commit/a25623a9757857f968193f685c46b96d044c2f3f))
* **state_machine:** Validate the lifecycle table at compile time against declared rules ([#325](https://github.com/embedded-pro/e-foc/issues/325)) ([6d910bc](https://github.com/embedded-pro/e-foc/commit/6d910bcf41dc1a644adb374e19a2be297348faa5))
* **supervision:** Feed the watchdog from proven control-system health ([#268](https://github.com/embedded-pro/e-foc/issues/268)) ([#304](https://github.com/embedded-pro/e-foc/issues/304)) ([1dea864](https://github.com/embedded-pro/e-foc/commit/1dea864e41bc88cb1748389d6323bc8beb7fe179))


### Bug Fixes

* Abort calibration services and release phase-current slot ([#258](https://github.com/embedded-pro/e-foc/issues/258)) ([cbb4528](https://github.com/embedded-pro/e-foc/commit/cbb4528d55e2549622f9e9bc2faacd55f26e0fa0))
* Account every NVM writer, keep busy calibration saves, and guard identification overlap ([#330](https://github.com/embedded-pro/e-foc/issues/330)) ([30330f2](https://github.com/embedded-pro/e-foc/commit/30330f27c21901d103b3d65e476f8d00364b96fd))
* Add wire contract definition and payload validation for FOC motor CAN ([#310](https://github.com/embedded-pro/e-foc/issues/310)) ([df42c8e](https://github.com/embedded-pro/e-foc/commit/df42c8eee7382feb9989155a699d25779c948caa))
* Address critical and high-severity findings from [#255](https://github.com/embedded-pro/e-foc/issues/255) ([#256](https://github.com/embedded-pro/e-foc/issues/256)) ([b31502e](https://github.com/embedded-pro/e-foc/commit/b31502e8476686ec4c501abf5d2ea4aae5ea3add))
* **calibration:** Make full mechanical calibration operational and validated ([#272](https://github.com/embedded-pro/e-foc/issues/272)) ([#301](https://github.com/embedded-pro/e-foc/issues/301)) ([bbdfe95](https://github.com/embedded-pro/e-foc/commit/bbdfe95d585fe88aff5481707a0c436fd19ba3a5))
* **calibration:** Measure the current offsets only once the rotor is at rest ([#413](https://github.com/embedded-pro/e-foc/issues/413)) ([5135f6e](https://github.com/embedded-pro/e-foc/commit/5135f6ef4f1ca46bf5bbe0d000a243a13252c60a))
* **calibration:** Prevent use-after-free when mode selected during pending mech-ident dispatch ([#286](https://github.com/embedded-pro/e-foc/issues/286)) ([9bae8bc](https://github.com/embedded-pro/e-foc/commit/9bae8bce19653f3b3afc607571f6b9e1a38c1449))
* Close ISR setpoint tear, alignment wrap, lost algorithm persists and host no-op ([#329](https://github.com/embedded-pro/e-foc/issues/329)) ([487af99](https://github.com/embedded-pro/e-foc/commit/487af991a9af41c31899a0c75ea0bbc0d2c581f7))
* Code quality and safety improvements for issues [#287](https://github.com/embedded-pro/e-foc/issues/287)–[#292](https://github.com/embedded-pro/e-foc/issues/292) ([#298](https://github.com/embedded-pro/e-foc/issues/298)) ([4fa5878](https://github.com/embedded-pro/e-foc/commit/4fa58789d56ebb4c08ee73d492aaf2ebde83134c))
* **cogging:** Keep a cogging map only when both directions agree on it ([#403](https://github.com/embedded-pro/e-foc/issues/403)) ([3570267](https://github.com/embedded-pro/e-foc/commit/3570267ed415d9824255bf354a056a0602398a09))
* **core:** CLI parsing, units, speed loop, fault latch/budget, external calibration lifecycle ([#411](https://github.com/embedded-pro/e-foc/issues/411)) ([42754b0](https://github.com/embedded-pro/e-foc/commit/42754b06a1f3196c3939c410dd5f3b7c676a9f6b))
* **deps:** Update all submodules to latest main ([#333](https://github.com/embedded-pro/e-foc/issues/333)) ([cd20e65](https://github.com/embedded-pro/e-foc/commit/cd20e657b5d94d132017c2309b27b44a701cee3b))
* **docs:** Copy TikZ SVGs to site and rewrite paths for HTML output ([#254](https://github.com/embedded-pro/e-foc/issues/254)) ([86b4859](https://github.com/embedded-pro/e-foc/commit/86b48597c07f117fd1d501ee4f42fcb25223eba5))
* **docs:** Render TikZ figures to SVG for HTML booklet output ([#253](https://github.com/embedded-pro/e-foc/issues/253)) ([2834596](https://github.com/embedded-pro/e-foc/commit/28345960f5341e03ed8c888dabe48803bca230d0))
* **elec-ident:** Hold the resistance step at mid-rail and rewrite it every sample, so the dead-time correction reaches it ([#405](https://github.com/embedded-pro/e-foc/issues/405)) ([cdb55ff](https://github.com/embedded-pro/e-foc/commit/cdb55ff3883800a59647c78e91cae6edab6677cf))
* **elec-ident:** Steady the online inductance with a 2 s memory and a 50 Hz d-axis excitation ([#397](https://github.com/embedded-pro/e-foc/issues/397)) ([712f24f](https://github.com/embedded-pro/e-foc/commit/712f24f4c56de1f91da67f8b09a71ab27aa7e3cc))
* Fix hw configuration ([#74](https://github.com/embedded-pro/e-foc/issues/74)) ([e00421e](https://github.com/embedded-pro/e-foc/commit/e00421e5d530cc9b0410fcd8b156bff6b176c819))
* **foc:** Pair the online electrical estimate with the duty that acted ([#395](https://github.com/embedded-pro/e-foc/issues/395)) ([45dcaa4](https://github.com/embedded-pro/e-foc/commit/45dcaa4b36719143709af98902057a16294c9647))
* **foc:** Root-cause and fix the LQI speed loop [@sil-known-defect](https://github.com/sil-known-defect) ([#321](https://github.com/embedded-pro/e-foc/issues/321)) ([e72fd08](https://github.com/embedded-pro/e-foc/commit/e72fd080dc183294f454e01b5af92c9ab9937b8a))
* **foc:** Run the online estimator's d-axis test current in bursts ([#400](https://github.com/embedded-pro/e-foc/issues/400)) ([f5dda84](https://github.com/embedded-pro/e-foc/commit/f5dda84e9ed7d0fe00bcf23d02d782c02fa16a94))
* **foc:** Stop the PID position integral winding while the rotor stands still ([#393](https://github.com/embedded-pro/e-foc/issues/393)) ([b3c1efa](https://github.com/embedded-pro/e-foc/commit/b3c1efacdbcf101d539cb2cd5af957a01afb08c8))
* High-severity findings from [#255](https://github.com/embedded-pro/e-foc/issues/255) — real-time, control, docs and metrics ([#259](https://github.com/embedded-pro/e-foc/issues/259)) ([e8d68b3](https://github.com/embedded-pro/e-foc/commit/e8d68b3160322413df5d0e5c11ed02f07f0b3212))
* Hil bringup ident watchdog ([#351](https://github.com/embedded-pro/e-foc/issues/351)) ([bbf94a3](https://github.com/embedded-pro/e-foc/commit/bbf94a3b3dd9cc9ee8a54b64429acc59080d509f))
* **identification:** Deliver identification outcomes from the event loop ([#336](https://github.com/embedded-pro/e-foc/issues/336)) ([4cc7072](https://github.com/embedded-pro/e-foc/commit/4cc70725d810acc3f69f65d40b5238b8650e4e46))
* **identification:** Make the online mechanical estimator converge and publish on the bench motor ([#359](https://github.com/embedded-pro/e-foc/issues/359)) ([19e11e9](https://github.com/embedded-pro/e-foc/commit/19e11e9fe8e455224f6f6dc28207d962fc210c8b))
* **identification:** Make the pole-pair sweep immune to where the rotor rests ([#355](https://github.com/embedded-pro/e-foc/issues/355)) ([4245399](https://github.com/embedded-pro/e-foc/commit/42453992d34e30174fc6ec8f948beb9e790b90ab))
* **identification:** Size the window from the noise the encoder shows ([#354](https://github.com/embedded-pro/e-foc/issues/354)) ([f5d4bb4](https://github.com/embedded-pro/e-foc/commit/f5d4bb4d4a3ed6842eaab5f05bfeff0e8e76c194))
* **identification:** Take the online inductance against the excitation, not the noisy samples ([#386](https://github.com/embedded-pro/e-foc/issues/386)) ([e061c5b](https://github.com/embedded-pro/e-foc/commit/e061c5ba3017f33127c8582a7b027a8c7de30afc))
* **identification:** Weight the torque by the triangle the acceleration carries ([#352](https://github.com/embedded-pro/e-foc/issues/352)) ([d41b267](https://github.com/embedded-pro/e-foc/commit/d41b2679a54327844fd8db4480e8207c049b073c))
* Implement verified remediation findings from audit ([#236](https://github.com/embedded-pro/e-foc/issues/236)) ([4416c85](https://github.com/embedded-pro/e-foc/commit/4416c85eaeaaa2333c3219a019bcb2b4552042eb))
* **integration_tests:** Read the target's answers on hardware ([#358](https://github.com/embedded-pro/e-foc/issues/358)) ([bcf032e](https://github.com/embedded-pro/e-foc/commit/bcf032ee3a4d379adea942d1093b98f757658620))
* Keep faults across mode switches and carry identification results over CAN ([#328](https://github.com/embedded-pro/e-foc/issues/328)) ([53bf2c2](https://github.com/embedded-pro/e-foc/commit/53bf2c27d6633e9a5746c60abab3e165948a4dea))
* **mech-ident:** Fit each direction of rotation separately in the online friction estimate ([#394](https://github.com/embedded-pro/e-foc/issues/394)) ([8f50956](https://github.com/embedded-pro/e-foc/commit/8f50956cf6baa259966efc69fcb89413d66ae299))
* **mech-ident:** Fit the friction over whole turns of the rotor ([#407](https://github.com/embedded-pro/e-foc/issues/407)) ([af26330](https://github.com/embedded-pro/e-foc/commit/af263303e8f83b360259d0683370917307f3d3fd))
* **mech-ident:** Fit the identification windows from the event loop ([#414](https://github.com/embedded-pro/e-foc/issues/414)) ([f70e410](https://github.com/embedded-pro/e-foc/commit/f70e410ee2e3019d5fc05cdfdb18f903e4466d43))
* **mech-ident:** Publish the online friction from constant-speed runs, pooled over both directions ([#417](https://github.com/embedded-pro/e-foc/issues/417)) ([ff1a228](https://github.com/embedded-pro/e-foc/commit/ff1a22827fe4326bec51d766b8fe672af632a921))
* **platform:** Reclaim SRAM held by duplicated and unreachable storage ([#307](https://github.com/embedded-pro/e-foc/issues/307)) ([1c942ec](https://github.com/embedded-pro/e-foc/commit/1c942ec76804c63c34bcc69530a27d5686b5452f))
* **platforms:** Start the ST application, cap FRDM current, sample the 123 low side at zero, guard the TI encoder ([#412](https://github.com/embedded-pro/e-foc/issues/412)) ([54a7cab](https://github.com/embedded-pro/e-foc/commit/54a7cabc1fe54f04d8506478dc87975816a3d69a)), closes [#360](https://github.com/embedded-pro/e-foc/issues/360) [#363](https://github.com/embedded-pro/e-foc/issues/363) [#364](https://github.com/embedded-pro/e-foc/issues/364) [#368](https://github.com/embedded-pro/e-foc/issues/368)
* **position:** Report no demanded speed while LQR or LQI commands the current ([#404](https://github.com/embedded-pro/e-foc/issues/404)) ([b424240](https://github.com/embedded-pro/e-foc/commit/b4242401e466efc6caa32b18aae05ce1df40fa2c))
* PWM bootstrap and no-sample watchdog for R/L identification ([#285](https://github.com/embedded-pro/e-foc/issues/285)) ([e562ec1](https://github.com/embedded-pro/e-foc/commit/e562ec11ea9626deb8def9fc7ec298af7b809f1d))
* Reject CAN electrical identification outside stopped lifecycle states ([#282](https://github.com/embedded-pro/e-foc/issues/282)) ([51da155](https://github.com/embedded-pro/e-foc/commit/51da155807c33fabf7c4b1bc13bf695fc93edee2))
* Require valid rotor reference before enabling after reset ([#284](https://github.com/embedded-pro/e-foc/issues/284)) ([19446ee](https://github.com/embedded-pro/e-foc/commit/19446eea6834b324fce6fc6ffe252516eba6aa51))
* Resolve contradictory requirements, design docs and CAN wire format ([#280](https://github.com/embedded-pro/e-foc/issues/280)) ([#281](https://github.com/embedded-pro/e-foc/issues/281)) ([6b6768e](https://github.com/embedded-pro/e-foc/commit/6b6768ef93bf7def5c1b98cf112095d240a918ea))
* Root-cause every held-out SIL scenario and run the whole suite by default ([#324](https://github.com/embedded-pro/e-foc/issues/324)) ([9fface9](https://github.com/embedded-pro/e-foc/commit/9fface963ab37e43a600013081101528010eb527))
* **safety:** Prevent partial calibration from entering Ready ([#283](https://github.com/embedded-pro/e-foc/issues/283)) ([ce1afab](https://github.com/embedded-pro/e-foc/commit/ce1afabe4f47721285a82befd8d31fab342f4b03))
* **sil:** Let the plant drive its windings through the power stage and read them through the sense chain together ([#408](https://github.com/embedded-pro/e-foc/issues/408)) ([7174d2a](https://github.com/embedded-pro/e-foc/commit/7174d2ae101dd5ca5d8e300e8b8522e3e4c9f26e))
* **state_machine:** Make fault observation atomic across the enable sequence ([#271](https://github.com/embedded-pro/e-foc/issues/271)) ([#305](https://github.com/embedded-pro/e-foc/issues/305)) ([d5343d3](https://github.com/embedded-pro/e-foc/commit/d5343d3a72892336b6e058832492592f3686cd38))
* **ti:** Keep every phase readable by its low-side shunt ([#357](https://github.com/embedded-pro/e-foc/issues/357)) ([302a2fe](https://github.com/embedded-pro/e-foc/commit/302a2feb631cd04b3beb7ac08385af19d69eb58a))
* **ti:** Read the last phase current inside its low-side window ([#387](https://github.com/embedded-pro/e-foc/issues/387)) ([58139fc](https://github.com/embedded-pro/e-foc/commit/58139fc045bd83dc0991336bd5d348e7e5b93e5d))
* **ti:** Trip on any phase current beyond the board's over-current threshold ([#392](https://github.com/embedded-pro/e-foc/issues/392)) ([aa934e8](https://github.com/embedded-pro/e-foc/commit/aa934e88296003caa1c230734741ddb5a55a678b))
* **ti:** Trip the bridge on bus undervoltage and trace the fault code ([#356](https://github.com/embedded-pro/e-foc/issues/356)) ([71ecfc2](https://github.com/embedded-pro/e-foc/commit/71ecfc2bbab1011ea161ab29b0ab1ee99c230af6))
* **tools:** Can_commander node routing/busy/rounding/decoding, hardware_bridge connect and send lifetime; float test asserts ([#410](https://github.com/embedded-pro/e-foc/issues/410)) ([db5e389](https://github.com/embedded-pro/e-foc/commit/db5e38970533bc6a1751798b5fcf002c9a9fba48))
* **tuning:** Apply shared finite bounds and stopped-state policy to tuning ingress ([#273](https://github.com/embedded-pro/e-foc/issues/273)) ([#299](https://github.com/embedded-pro/e-foc/issues/299)) ([2c0756f](https://github.com/embedded-pro/e-foc/commit/2c0756f071b612003da39b9d5d64bcdd05a3243d))


### Performance Improvements

* Cut RAM to ~25 KB and flash to ~204 KB on the EK-TM4C123GXL ([#416](https://github.com/embedded-pro/e-foc/issues/416)) ([e6cbcf7](https://github.com/embedded-pro/e-foc/commit/e6cbcf7b22c69ee3f50159428ce64503cc5f67a9))
* **ti:** Take hal-ti's comparator-only PWM writes ([#415](https://github.com/embedded-pro/e-foc/issues/415)) ([514dc56](https://github.com/embedded-pro/e-foc/commit/514dc56e99fd2a07fc20c5636b55ba557e3324b0))
