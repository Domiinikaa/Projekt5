// Część 1 (stos): klasa stack<K, V, C>::data, czyli dane stosu bez
// kopiowania przy modyfikowaniu. Wklejamy ją do stack.h za klasą stack
// (z prywatnym class data;), przed końcem przestrzeni nazw cxx.
// Potrzebuje nagłówków <cstddef>, <list>, <map> i <utility>.
//
// Interfejs dla klasy stack, która sprawdza argumenty i zgłasza
// invalid_argument:
//   data(), data(data const &)    pusty stos, pełna kopia w O(n log n)
//   size(), count(key)            O(1), O(log n)
//   push(key, value)              O(log n), silna gwarancja
//   pop(), pop(key)               O(1), O(log n)
//   front(), front(key)           O(1), O(log n), także w wersjach const
//   clear()                       O(n)
//   key_iterator, keys_begin(), keys_end() - dla const_iterator

    // Dane stosu, bez kopiowania przy modyfikowaniu. Elementy leżą w liście
    // od spodu do wierzchołka, a każdy klucz raz w mapie, razem z liczbą
    // i najnowszym ze swoich elementów. Element pamięta poprzedni element
    // o tym samym kluczu, więc po znalezieniu klucza pop działa w O(1).
    // Metody nie sprawdzają argumentów: pop i front wymagają niepustego
    // stosu, a wersje z kluczem - klucza obecnego na stosie.
    template <typename K, typename V, typename C>
    class stack<K, V, C>::data {
        struct element;
        using element_list = std::list<element>;
        using element_iterator = typename element_list::iterator;

        // Elementy o jednym kluczu: ile ich jest i który jest najnowszy.
        struct key_entry {
            std::size_t count = 0;
            element_iterator newest{};
        };

        using key_map = std::map<K, key_entry, C>;
        using key_entry_iterator = typename key_map::iterator;

        struct element {
            explicit element(V const &stored_value) : value(stored_value) {}

            key_entry_iterator key{};
            // Ważny, gdy przed tym elementem jest inny o tym samym kluczu.
            element_iterator previous_with_key{};
            V value;
        };

    public:
        using key_iterator = typename key_map::const_iterator;

        data() = default;

        // O(n log n). Gdy wstawienie zgłosi wyjątek, składowe niszczą już
        // skopiowane elementy, a oryginał jest nietknięty.
        data(data const &other) : keys(other.keys.key_comp()) {
            for (element const &copied : other.elements) {
                push(copied.key->first, copied.value);
            }
        }

        // Przypisanie skopiowałoby iteratory wskazujące cudze kontenery.
        data &operator=(data const &) = delete;

        // O(1).
        std::size_t size() const noexcept {
            return elements.size();
        }

        // O(log n).
        std::size_t count(K const &key) const {
            key_iterator found = keys.find(key);
            return found == keys.end() ? 0 : found->second.count;
        }

        // O(log n), silna gwarancja: wyjątek mogą zgłosić tylko emplace_back
        // do osobnej listy i try_emplace, a przy wyjątku żadne z nich
        // niczego nie zmienia. Dalej są tylko przypisania iteratorów i splice.
        void push(K const &key, V const &value) {
            element_list pushed;
            pushed.emplace_back(value);
            key_entry_iterator entry = keys.try_emplace(key).first;

            pushed.front().key = entry;
            pushed.front().previous_with_key = entry->second.newest;
            entry->second.newest = pushed.begin();
            ++entry->second.count;
            elements.splice(elements.end(), pushed);
        }

        // O(1). Wierzchołek jest też najnowszym elementem o swoim kluczu.
        void pop() noexcept {
            pop_newest(elements.back().key);
        }

        // O(log n). Wyjątek może zgłosić tylko find, przed jakąkolwiek zmianą.
        void pop(K const &key) {
            pop_newest(keys.find(key));
        }

        // O(1).
        std::pair<K const &, V &> front() noexcept {
            element &top = elements.back();
            return {top.key->first, top.value};
        }

        // O(1).
        std::pair<K const &, V const &> front() const noexcept {
            element const &top = elements.back();
            return {top.key->first, top.value};
        }

        // O(log n).
        V &front(K const &key) {
            return keys.find(key)->second.newest->value;
        }

        // O(log n).
        V const &front(K const &key) const {
            return keys.find(key)->second.newest->value;
        }

        // O(n).
        void clear() noexcept {
            elements.clear();
            keys.clear();
        }

        // O(1).
        key_iterator keys_begin() const noexcept {
            return keys.begin();
        }

        // O(1).
        key_iterator keys_end() const noexcept {
            return keys.end();
        }

    private:
        // O(1), bez wyjątków. Usuwa najnowszy element o kluczu entry, a gdy
        // był ostatnim, także klucz.
        void pop_newest(key_entry_iterator entry) noexcept {
            element_iterator newest = entry->second.newest;
            entry->second.newest = newest->previous_with_key;
            --entry->second.count;
            if (entry->second.count == 0) {
                keys.erase(entry);
            }
            elements.erase(newest);
        }

        key_map keys;
        element_list elements;
    };
