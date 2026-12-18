// An extra account settings row for the verified Bedrock menu. All actions stay in the game's own UI.
function NickelProfileExit() {
    const account = Wo(PR);
    const session = Wo(cx);
    const strings = om("PlayerOptionsModal");
    const label = strings.t(".signOut");
    const narrow = Yue(54);
    const previous = t.useRef(0);
    const [failed, setFailed] = t.useState(false);
    const allowed = (user, world) => Boolean(user && user.isLoggedInWithMicrosoftAccount &&
        world && (world.isInGame === false || world.isInGame === 0));
    const visible = T(allowed, [], [account, session]);
    const unavailable = T(user => !user || typeof user.signOutOfMicrosoftAccount !== "function", [], [account]);
    const position = T(small => small ? "bottom" : "right", [], [narrow]);
    const press = J((user, world) => () => {
        if (!allowed(user, world) || typeof user.signOutOfMicrosoftAccount !== "function") return;
        const now = Date.now();
        if (previous.current && now - previous.current < 1000) return;
        previous.current = now;
        try {
            const result = user.signOutOfMicrosoftAccount();
            if (result === false) setFailed(true);
            else if (result && typeof result.catch === "function") result.catch(() => setFailed(true));
        } catch {
            setFailed(true);
        }
    }, [], [account, session]);
    return t.createElement(oe, {when: visible},
        t.createElement(qK, {
            title: "Minecraft",
            description: failed ? (label === "Выход" ? "Не удалось выйти из Minecraft" : "Minecraft sign-out failed") : undefined,
            buttonPosition: position,
            buttons: t.createElement(ime, {
                inputLegend: label, variant: "secondary", disabled: unavailable,
                fullWidth: narrow, onClick: press, "data-testid": "nickel-profile-sign-out"
            }, label)
        }));
}
