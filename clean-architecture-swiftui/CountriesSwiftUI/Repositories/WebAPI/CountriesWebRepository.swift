//
//  CountriesWebRepository.swift
//  CountriesSwiftUI
//
//  Created by Alexey on 7/11/24.
//  Copyright © 2024 Alexey Naumov. All rights reserved.
//

import Foundation

protocol CountriesWebRepository: WebRepository {
    func countries() async throws -> [ApiModel.Country]
    func details(country: DBModel.Country) async throws -> ApiModel.CountryDetails
}

// restcountries.com (v2/v3.1) was retired and now requires a paid account, so this repository
// sources static reference data from the open mledoze/countries dataset and merges in live
// population figures from the free World Bank API.
struct RealCountriesWebRepository: CountriesWebRepository {

    let session: URLSession
    let baseURL: String

    init(session: URLSession) {
        self.session = session
        self.baseURL = "https://raw.githubusercontent.com/mledoze/countries/master"
    }

    func countries() async throws -> [ApiModel.Country] {
        async let rawCountries: [RawCountry] = call(endpoint: API.allCountries)
        async let population = fetchPopulationByISO3()
        let countries = try await rawCountries
        let populationByISO3 = (try? await population) ?? [:]
        return countries.map { $0.toApiModel(population: populationByISO3[$0.cca3] ?? 0) }
    }

    func details(country: DBModel.Country) async throws -> ApiModel.CountryDetails {
        let rawCountries: [RawCountry] = try await call(endpoint: API.allCountries)
        guard let match = rawCountries.first(where: { $0.cca3 == country.alpha3Code }) else {
            throw APIError.unexpectedResponse
        }
        return match.toDetailsApiModel()
    }

    private func fetchPopulationByISO3() async throws -> [String: Int] {
        guard let url = URL(string:
            "https://api.worldbank.org/v2/country/all/indicator/SP.POP.TOTL?format=json&per_page=20000&mrnev=1"
        ) else { return [:] }
        let (data, _) = try await session.data(from: url)
        let response = try JSONDecoder().decode(WorldBankResponse.self, from: data)
        var result: [String: Int] = [:]
        for entry in response.entries {
            if let value = entry.value {
                result[entry.countryiso3code] = value
            }
        }
        return result
    }
}

// MARK: - Endpoints

extension RealCountriesWebRepository {
    enum API {
        case allCountries
    }
}

extension RealCountriesWebRepository.API: APICall {
    var path: String {
        switch self {
        case .allCountries:
            return "/countries.json"
        }
    }
    var method: String { "GET" }
    var headers: [String: String]? { ["Accept": "application/json"] }
    func body() throws -> Data? { nil }
}

// MARK: - mledoze/countries raw response model

extension RealCountriesWebRepository {

    struct RawCountry: Decodable {
        struct Name: Decodable { let common: String }
        struct Translation: Decodable { let common: String }
        struct Currency: Decodable { let name: String?; let symbol: String? }

        let name: Name
        let translations: [String: Translation]
        let capital: [String]?
        let currencies: [String: Currency]?
        let borders: [String]?
        let cca2: String
        let cca3: String

        func toApiModel(population: Int) -> ApiModel.Country {
            ApiModel.Country(
                name: name.common,
                translations: translatedNames(),
                population: population,
                flag: URL(string: "https://flagcdn.com/w640/\(cca2.lowercased()).jpg"),
                alpha3Code: cca3)
        }

        func toDetailsApiModel() -> ApiModel.CountryDetails {
            ApiModel.CountryDetails(
                capital: capital?.first ?? "",
                currencies: (currencies ?? [:]).map { code, value in
                    ApiModel.Currency(code: code, symbol: value.symbol, name: value.name ?? code)
                },
                borders: borders)
        }

        private func translatedNames() -> [String: String?] {
            var result: [String: String?] = [:]
            for (iso3, translation) in translations {
                guard let iso1 = RealCountriesWebRepository.languageCodes[iso3] else { continue }
                result[iso1] = translation.common
            }
            return result
        }
    }

    // mledoze/countries keys translations by ISO 639-2 code; the app looks them up by ISO 639-1.
    static let languageCodes: [String: String] = [
        "ara": "ar", "ces": "cs", "deu": "de", "est": "et", "fin": "fi", "fra": "fr",
        "hrv": "hr", "hun": "hu", "ita": "it", "jpn": "ja", "kor": "ko", "nld": "nl",
        "per": "fa", "pol": "pl", "por": "pt", "rus": "ru", "slk": "sk", "spa": "es",
        "srp": "sr", "swe": "sv", "tur": "tr", "urd": "ur", "zho": "zh", "bre": "br"
    ]
}

// MARK: - World Bank population response

private struct WorldBankResponse: Decodable {
    let entries: [Entry]

    struct Entry: Decodable {
        let countryiso3code: String
        let value: Int?
    }

    init(from decoder: Decoder) throws {
        var container = try decoder.unkeyedContainer()
        _ = try? container.decode(WorldBankMeta.self)
        entries = (try? container.decode([Entry].self)) ?? []
    }
}

private struct WorldBankMeta: Decodable {}
