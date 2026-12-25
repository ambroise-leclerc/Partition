// Small helpers to build the page without a framework.
type Child = Node | string | null | false | undefined;
type Attributes = Record<string, unknown>;

/// An element: `on…` attributes are listeners, `true` and `false` set or leave out an attribute.
export function h<K extends keyof HTMLElementTagNameMap>(name: K, attributes: Attributes = {}, ...children: Child[]): HTMLElementTagNameMap[K] {
    const node = document.createElement(name);
    for (const [key, value] of Object.entries(attributes)) {
        if (key.startsWith('on')) node.addEventListener(key.slice(2), value as EventListener);
        else if (value === true) node.setAttribute(key, '');
        else if (value !== false && value !== undefined && value !== null) node.setAttribute(key, String(value));
    }
    node.append(...children.filter((c): c is Node | string => c !== null && c !== false && c !== undefined));
    return node;
}

const paths: Record<string, string> = {
    library: 'M4 4h3.500v16H4zM9 4h3.500v16H9zM14.200 5.100l3.300-.9L21.600 19l-3.300.9z', search: 'M10.500 4a6.500 6.500 0 0 1 5.200 10.400l4.500 4.500-1.400 1.400-4.500-4.500A6.500 6.500 0 1 1 10.500 4zm0 2a4.500 4.500 0 1 0 0 9 4.500 4.500 0 0 0 0-9z',
    download: 'M11 4h2v8.200l3-3 1.400 1.400L12 16l-5.400-5.400L8 9.200l3 3zM5 18h14v2H5z', import: 'M11 16V7.800l-3 3-1.400-1.400L12 4l5.400 5.400L16 10.800l-3-3V16zM5 18h14v2H5z', done: 'M9.500 16.200L5.300 12l-1.400 1.400 5.600 5.600L20.500 8l-1.400-1.400z',
    remove: 'M9 3h6l1 2h4v2H4V5h4zM6 8h12l-1 13H7zm3 2l.5 9h1.500l-.4-9zm4.400 0L13 19h1.500l.5-9z', wait: 'M12 4a8 8 0 1 1-8 8h2a6 6 0 1 0 6-6z', sliders: 'M4 6h9v2H4zM17 6h3v2h-3zM14 4h2v6h-2zM4 11h3v2H4zM11 11h9v2h-9zM8 9h2v6H8zM4 16h9v2H4zM17 16h3v2h-3zM14 14h2v6h-2z',
    play: 'M7 4.5v15l12-7.5z', pause: 'M7 5h3.5v14H7zM13.5 5H17v14h-3.5z', start: 'M6 5h2.5v14H6zM19 5v14l-9.5-7z',
    loop: 'M7 7h9l-2-2 1.4-1.4L19.800 8l-4.400 4.400L14 11l2-2H9v4H7zM17 17H8l2 2-1.400 1.400L4.200 16l4.400-4.400L10 13l-2 2h7v-4h2z',
    metronome: 'M9 3h6l4 18H5zM10.600 5l-2.900 13h8.600l-1.300-6-3.300 4-1.200-1 3.800-4.700L13.400 5z', panel: 'M4 5h16v14H4zM6 7v10h7V7zM15 7v10h3V7z',
    close: 'M6.400 5L12 10.600 17.600 5 19 6.400 13.400 12l5.600 5.600-1.400 1.400L12 13.400 6.400 19 5 17.600 10.600 12 5 6.400z',
};
export function icon(name: string) {
    const svg = document.createElementNS('http://www.w3.org/2000/svg', 'svg'), path = document.createElementNS('http://www.w3.org/2000/svg', 'path');
    svg.setAttribute('viewBox', '0 0 24 24');
    svg.setAttribute('class', 'icon');
    svg.setAttribute('aria-hidden', 'true');
    path.setAttribute('d', paths[name]);
    path.setAttribute('fill-rule', 'evenodd');
    svg.append(path);
    return svg;
}

/// Exclusive choices side by side.
export class Segmented<T extends string | number> {
    readonly node: HTMLElement;
    private readonly buttons: HTMLButtonElement[];
    constructor(label: string, name: string, private readonly choices: {value: T; text: string; title?: string; className?: string}[], change: (value: T) => void) {
        this.buttons = choices.map(({value, text, title, className}) => h('button', {type: 'button', id: `${name}-${value}`, title, class: className, 'aria-pressed': 'false', onclick: () => change(value)}, text));
        this.node = h('div', {class: 'segmented', role: 'group', 'aria-label': label}, ...this.buttons);
    }
    show(value: T) { this.choices.forEach((c, i) => this.buttons[i].setAttribute('aria-pressed', String(c.value === value))); }
}

export const percent = (value: number) => `${Math.round(value * 100)} %`;
