// Nazwy są w stylu biblioteki standardowej (snake_case), tak jak wymagany
// interfejs.

#ifndef STACK_H
#define STACK_H

#include <cstddef>
#include <functional>
#include <iterator>
#include <list>
#include <map>
#include <memory>
#include <stdexcept>
#include <utility>

namespace cxx {

    // Stos par klucz-wartość z kopiowaniem przy modyfikowaniu. Kopie stosu
    // współdzielą dane (klasa data niżej) przez shared_ptr. Stos robi własną
    // kopię danych dopiero przed modyfikacją, gdy dane są współdzielone.
    // Pusty wskaźnik oznacza pusty stos, np. po przeniesieniu.
    template <typename K, typename V, typename C = std::less<K>>
    class stack {
        class data;

    public:
        // Iterator po kluczach w kolejności wyznaczonej przez C.
        class const_iterator {
        public:
            using iterator_category = std::forward_iterator_tag;
            using value_type = K;
            using difference_type = std::ptrdiff_t;
            using pointer = K const *;
            using reference = K const &;

            const_iterator() noexcept = default;

            reference operator*() const noexcept {
                return current->first;
            }

            pointer operator->() const noexcept {
                return std::addressof(current->first);
            }

            const_iterator &operator++() noexcept {
                ++current;
                return *this;
            }

            const_iterator operator++(int) noexcept {
                const_iterator previous = *this;
                ++current;
                return previous;
            }

            // Operator != kompilator wyprowadza z == (C++20).
            bool operator==(const_iterator const &) const noexcept = default;

        private:
            friend stack;

            using key_iterator = typename data::key_iterator;

            explicit const_iterator(key_iterator position) noexcept
                : current(position) {}

            key_iterator current{};
        };

        // O(1). Tworzy dane od razu, żeby iteratory pustego stosu pozostały
        // ważne po pierwszym push.
        stack() : shared(std::make_shared<data>()) {}

        // O(1). Gdy ktoś może zmieniać wartości oryginału przez referencję
        // z front, kopia musi być pełna (O(n log n)), bo inaczej zmiana byłaby
        // widoczna w obu stosach.
        stack(stack const &other)
            : shared(other.unshareable ? std::make_shared<data>(*other.shared)
                                       : other.shared) {}

        // O(1). Przeniesiony stos zostaje pusty.
        stack(stack &&other) noexcept
            : shared(std::move(other.shared)),
              unshareable(std::exchange(other.unshareable, false)) {}

        ~stack() = default;

        // O(1) plus zniszczenie nadpisanych danych. Kopiowanie odbywa się przy
        // tworzeniu argumentu, więc samo przypisanie nie zgłasza wyjątków.
        stack &operator=(stack other) noexcept {
            shared = std::move(other.shared);
            unshareable = other.unshareable;
            return *this;
        }

        // O(log n).
        void push(K const &key, V const &value) {
            modify([&](data &own) { own.push(key, value); });
        }

        // O(1).
        void pop() {
            check_not_empty();
            modify([](data &own) { own.pop(); });
        }

        // O(log n).
        void pop(K const &key) {
            check_contains(key);
            modify([&](data &own) { own.pop(key); });
        }

        // O(1). Daje dostęp do zmiany wartości, więc najpierw robi dane tylko
        // swoimi, a następna kopia stosu musi być pełna.
        std::pair<K const &, V &> front() {
            check_not_empty();
            modify([](data &) {});
            unshareable = true;
            return shared->front();
        }

        // O(1).
        std::pair<K const &, V const &> front() const {
            check_not_empty();
            return std::as_const(*shared).front();
        }

        // O(log n). Szukanie odbywa się w modify, więc gdy komparator zgłosi
        // wyjątek po skopiowaniu danych, stos zostaje przy starych danych.
        V &front(K const &key) {
            check_contains(key);
            V *found = nullptr;
            modify([&](data &own) { found = std::addressof(own.front(key)); });
            unshareable = true;
            return *found;
        }

        // O(log n).
        V const &front(K const &key) const {
            check_contains(key);
            return std::as_const(*shared).front(key);
        }

        // O(1).
        std::size_t size() const noexcept {
            return shared ? shared->size() : 0;
        }

        // O(log n).
        std::size_t count(K const &key) const {
            return shared ? shared->count(key) : 0;
        }

        // O(n). Własne dane czyści w miejscu, więc cend() pozostaje ważny,
        // a współdzielonych nie kopiuje, tylko przestaje ich używać (O(1)).
        void clear() noexcept {
            if (shared.use_count() == 1) {
                shared->clear();
            }
            else {
                shared.reset();
            }
            unshareable = false;
        }

        // O(1).
        const_iterator cbegin() const noexcept {
            return shared ? const_iterator(shared->keys_begin())
                          : const_iterator();
        }

        // O(1).
        const_iterator cend() const noexcept {
            return shared ? const_iterator(shared->keys_end())
                          : const_iterator();
        }

    private:
        void check_not_empty() const {
            if (size() == 0) {
                throw std::invalid_argument("stack: pusty stos");
            }
        }

        void check_contains(K const &key) const {
            if (count(key) == 0) {
                throw std::invalid_argument("stack: brak klucza");
            }
        }

        // Wykonuje operation na danych, które ma tylko ten stos: własnych
        // albo, gdy są współdzielone lub ich nie ma, na nowej kopii, którą
        // stos przejmuje dopiero po sukcesie. Wyjątek nie zmienia więc stosu
        // ani iteratorów, a w miejscu silną gwarancję dają operacje klasy
        // data. Zmiana unieważnia referencje z front, więc znów wolno
        // współdzielić dane.
        template <typename Operation>
        void modify(Operation operation) {
            if (shared.use_count() == 1) {
                operation(*shared);
            }
            else {
                std::shared_ptr<data> own =
                    shared ? std::make_shared<data>(*shared)
                           : std::make_shared<data>();
                operation(*own);
                shared = std::move(own);
            }
            unshareable = false;
        }

        std::shared_ptr<data> shared;
        // Czy ktoś może trzymać referencję do zmiany wartości z front.
        bool unshareable = false;
    };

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

} // namespace cxx

#endif // STACK_H
